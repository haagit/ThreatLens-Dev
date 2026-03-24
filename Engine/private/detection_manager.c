#include "detection_manager.h"
#include "preprocessor.h"
#include "policy_checker.h"
#include "url_classification_client.h"
#include "http_block_builder.h"
#include "packet_queue_manager.h"
#include "log_manager.h"

static pthread_t* g_detection_thread = NULL;
static int g_detection_thread_num = 0;

/**
 * @brief 하위 모듈 초기화 및 관리, 메인에서 스레드 생성 전 호출
 * @return int 0: 성공, -1: 실패 (실패 시 상세 로그 기록)
 */
int init_detection_manager(int detection_thread_num)
{
    if (detection_thread_num < 1)
    {
        LOG_ERROR("thread_num is less than 1");
        return -1;
    }
    g_detection_thread_num = detection_thread_num;
    g_detection_thread = (pthread_t*)calloc(g_detection_thread_num, sizeof(pthread_t));
    
    // 2. AI 분석 서버 통신용 클라이언트 초기화 (외부 통신 먼저 준비)
    if (init_url_client() != 0 ) 
    {
        LOG_ERROR("URL Client(AI) 초기화 실패");
        return -1;
    }
    
    return 0;
}

/**
 * @brief 탐지스레드 하위 모듈 할당해제, 프로그램 종료 전 메인에서 호출
 */
int free_detection_manager(void)
{
    free_url_client();

    // // 동적 할당된 스레드 핸들 배열 메모리 해제 필요
    // if (g_detection_thread != NULL)
    // {
    //     free(g_detection_thread);
    //     g_detection_thread = NULL;
    // }

    LOG_INFO("탐지 스레드 자원 해제 완료");
    return 0;
}

/**
 * @brief 탐지 워커 스레드 함수
 * @details 종료 신호 오면 즉시 종료됨 ( 큐에 남은 패킷까지는 처리하게 하고 싶은 경우 조건 수정 )
 * @param arg 메인에서 생성한 스레드 관련 정보 담고있는 구조체
 * @return 0: 정상종료 1: 비정상종료 
 */
void* detection_worker(void* arg)
{
    DetectionThreadArg* data = (DetectionThreadArg*)arg;
    if( data == NULL )
    {
        LOG_ERROR("Thread argument is NULL");
        return NULL; // TODO: 의미있는 리턴값으로 변경
    }

    int thread_num = data->thread_num;
    atomic_int* run_status = data->run_status;
    CapturedPacket pkt;
    PacketHeaders hdrs;
    ParseMeta p_meta = {0};
    int result = 0;
    int client_socket = create_socket(IFNAME_CLIENT);
    if (client_socket == -1)
    {
        LOG_ERROR("Detection Worker [%d] 소켓 생성 실패로 스레드 종료", thread_num);
        free(data);
        return NULL;
    }

    int server_socket = create_socket(IFNAME_SERVER);
    if (server_socket == -1)
    {
        LOG_ERROR("Detection Worker [%d] 소켓 생성 실패로 스레드 종료", thread_num);
        close(client_socket);
        free(data);
        return NULL;
    }
    
    CURL* curl = NULL;
    if(create_curl_handle(&curl) == -1 || curl == NULL)
    {
        LOG_ERROR("Detection Worker [%d] curl 핸들 생성 실패로 스레드 종료", thread_num);
        close(client_socket);
        close(server_socket);
        free(data);
        return NULL;
    }

    LOG_INFO("Detection Worker [%d] 가동 시작", thread_num);
    while(atomic_load(run_status))
    {
        result = dequeue(&pkt, thread_num);

        if(result == 1)
        {
            // 큐가 비어있는 경우 CPU 휴식 (usleep)
            usleep(1000);
            continue;
        }
        else if(result == -1)
        {
            LOG_ERROR("Worker [%d] dequeue 에러 발생", thread_num);
            break; // 큐 자체 에러는 스레드 종료
        }

        /* preprocessor */
        result = parse_packet_header(&pkt, &hdrs);
        if (result == -1)
        {
            LOG_ERROR("Worker [%d] parse_packet_header 에러 발생", thread_num);
            continue; // 헤더 파싱 에러 시 패킷 스킵처리 위해 continue처리 필요 break; -> continue;
        }
        else if (result == 1)
            continue;
        
        memset(&p_meta, 0, sizeof(ParseMeta));

        result = get_domain(&hdrs, &p_meta);
        if (result == -1)
        {
            LOG_ERROR("Worker [%d] get_domain 에러 발생", thread_num);
            continue; // 비정상 패킷인 경우로서 버리고 스레드 살릴 필요 있음 continue처리 필요
        }
        else if (result == 1)
            continue;
       
        if (fill_basic_info(&hdrs, &p_meta) == -1)
        {
            LOG_ERROR("fill_basic_info() failed");
            continue; // 정보 파싱 실패로 스레드 죽으면 안됨. 다음 패킷 처리 흐름 변경
        }
        /* preprocessor */

        /* policy checker */
        result = check_domain(&p_meta);
        /* policy checker */

        // 일단은 차단 사이트만 막는 식으로 처리함
        // 시간에 여유가 생길 시 경고창을 따로 띄워서 사용자에게 접근에 대한 선택을 줄 예정
        if (p_meta.action_taken == POLICY_BLOCK)
        {
            /* http_block_builder */
            if (send_http_block_packet(&p_meta, &hdrs, client_socket, server_socket) != 0)
            {
                LOG_ERROR("차단 패킷 전송 실패");
                // 차단에 실패하더라도 로깅은 해야 하므로 continue,break 하지 않고 아래로 흐름 유지
            }
            /* http_block_builder */
        }
        

        /* url_classifictaion_client */
        if (p_meta.action_taken == POLICY_UNKNOWN)
        {
            result = request_url_classification(curl, &p_meta);
            if (result == -1)
            {
                LOG_ERROR("request_url_classification() failed");
                continue; // 서버 장애시에도 엔진 죽지않게 해야함
            }
            /* url_classifictaion_client */
            
            if (p_meta.action_taken == 3)
            {
                /* http_block_builder */
                if (send_http_block_packet(&p_meta, &hdrs, client_socket, server_socket) != 0)
                {
                    LOG_ERROR("차단 패킷 전송 실패"); 
                    // 차단에 실패하더라도 로깅은 해야 하므로 continue,break 하지 않고 아래로 흐름 유지
                    
                }
                /* http_block_builder */
            }
        }
        
        // /* preprocessor */
        // 위에서 AI 서버 장애시 패킷에 대한 정보 로그를 남길 수 없음. 실패가 남지 않음 순서 위로 조정
        // if (fill_basic_info(&hdrs, &p_meta) == -1)
        // {
        //     LOG_ERROR("fill_basic_info() failed");
        //     break;
        // }
        // /* preprocessor */

        result = push_log(&p_meta);
        if (result == -1)
        {
            LOG_ERROR("push_log() failed");
        }
        else if (result == 1)
        {
            LOG_DEBUG("[LOG_DROP] Worker %d, Dropping log paket[ Domain:%s, SrcIP:%s ]", thread_num, p_meta.domain, p_meta.src_ip);
        }
    }
    LOG_INFO("Detection Worker [%d] 루프 종료 및 자원 해제 절차 수행", thread_num);
    close_curl(curl);
    close(server_socket);
    close(client_socket);
    free(data);

    return NULL; // TODO: 의미있는 리턴값으로 변경
}

int run_detection_manager(atomic_int* run_status)
{
    for (int i = 0; i < g_detection_thread_num; i++)
    {
        DetectionThreadArg* arg = (DetectionThreadArg*)malloc(sizeof(DetectionThreadArg));
        arg->thread_num = i;
        arg->run_status = run_status;

        if (create_thread(&g_detection_thread[i],
                            detection_worker,
                            (void*)arg, NULL, 1) != 0)
        {
            LOG_ERROR("Failed to create detection worker thread [%d]", i);
            free(arg);
            return -1;
        }

    }

    LOG_INFO("%d Detection workers spawned from run_detection_manager.", g_detection_thread_num);
    return 0;
}
