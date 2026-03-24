#include "packet_queue_manager.h"

static PacketQueue* g_queue = NULL;         // 관리 대상인 전체 패킷 큐 배열의 주소
static int g_queue_count = 0;               // 전체 큐의 개수 (분석 스레드 수와 동일)

int init_queue_manager(int queue_count)
{
    // 1. 중복 초기화 방지 (Singleton 패턴과 유사한 방어 코드)
    if (g_queue != NULL)
    {
        LOG_ERROR("Manager is already initialized");
        return -1;
    }

    if (queue_count < 1)
    {
        LOG_ERROR("queue_count is less than 1");
        return -1;
    }

    // 2. 힙(Heap) 영역에 큐 배열 동적 할당
    g_queue_count = queue_count;
    g_queue = (PacketQueue*)calloc(g_queue_count, sizeof(PacketQueue));
    if (g_queue == NULL)
    {
        LOG_ERROR("Failed to allocate memory for g_queue (calloc)");
        return -1;
    }

    // 3. 각 큐 내부 멤버 및 동기화 객체(Mutex) 초기화
    for (uint32_t i = 0; i < g_queue_count; i++)
    {
        g_queue[i].front = 0;
        g_queue[i].rear = 0;
        g_queue[i].count = 0;   
        // 뮤텍스 초기화 시도
        if (pthread_mutex_init(&(g_queue[i].lock), NULL) != 0)
        {
            LOG_ERROR("Failed pthread_mutex_init()");
            // 이전에 이미 초기화 성공한 뮤텍스들을 파괴해야 함
            for (uint32_t j = 0; j < i; j++)
            {
                pthread_mutex_destroy(&(g_queue[j].lock));
            }
            // 할당했던 배열 메모리 해제 및 상태 리셋
            free(g_queue);
            g_queue = NULL;
            g_queue_count = 0;
            return -1;
        }
    }

    LOG_INFO("Packet queue manager initialized successfully");
    return 0;
}

int enqueue(const struct pcap_pkthdr* header, const unsigned char* data)
{
    if (header->caplen < ETHER_HDR_LEN + sizeof(struct ip))
        return 0;

    int best_idx = -1;
    uint32_t min_count = MAX_SLOT_SIZE + 1;

    // 1. 최소 부하 큐 탐색 (Loose Check: 락 없이 빠르게 스캔)
    for (uint32_t i = 0; i < g_queue_count; i++)
    {
        if (g_queue[i].count < min_count)
        {
            min_count = g_queue[i].count;
            best_idx = i;
        }

        // 이미 비어있는 큐를 찾았다면 즉시 중단 (최적화)
        if (min_count == 0)
            break;
    }

    // 모든 큐가 꽉 찼는지 확인 (방어 코드)
    if (best_idx == -1 || min_count >= MAX_SLOT_SIZE)
    {
        LOG_ERROR("Not enough space of slots. Consider to extend size.");
        return -1;
    }

    PacketQueue* queue = &g_queue[best_idx];

    // 2. 패킷 데이터 복사
    CapturedPacket* slot = &(queue->slots[queue->rear]);
    
    uint32_t copy_len = header->caplen;
    if (copy_len > MAX_PACKET_SIZE)
    {
        copy_len = MAX_PACKET_SIZE;
    }

    memcpy(slot->data, data, (size_t)copy_len);
    slot->captured_len = copy_len;
    slot->header = *header;

    pthread_mutex_lock(&(queue->lock));

    // 3. 인덱스 및 카운트 업데이트
    queue->rear = (queue->rear + 1) % MAX_SLOT_SIZE;
    queue->count++;

    pthread_mutex_unlock(&(queue->lock));

    return 0;
}

int dequeue(CapturedPacket* out_packet, int thread_number)
{
    // 1. 유효성 검사: 포인터 및 인덱스 범위 확인
    if (out_packet == NULL || g_queue_count <= thread_number)
    {
        LOG_ERROR("Invalid argument (NULL) or thread_number.");
        return -1;
    }

    PacketQueue* queue = &g_queue[thread_number];

    // 2. 체크 (Lock-free): 불필요한 뮤텍스 락 오버헤드를 방지하기 위한 최적화
    // detection manager는 각자 자기 전용 큐만 사용하므로, 여기서 0이면 락 없이 즉시 리턴 가능
    if (queue->count == 0)
        return 1;

    // 3. 데이터 추출: 큐의 front 위치에서 데이터를 복사
    CapturedPacket* slot_front = &(queue->slots[queue->front]);

    // 구조체 대입을 통한 헤더 복사 (컴파일러 최적화 유도)
    out_packet->header = slot_front->header;
    out_packet->captured_len = slot_front->captured_len;

    // 가변 길이 페이로드 복사 (size_t 캐스팅으로 안정성 확보)
    memcpy(out_packet->data, slot_front->data, (size_t)slot_front->captured_len);

    pthread_mutex_lock(&(queue->lock));

    // 4. 큐 상태 업데이트: 순환 큐 인덱스 이동 및 카운트 감소
    queue->front = (queue->front + 1) % MAX_SLOT_SIZE;
    queue->count--;

    slot_front->captured_len = 0;

    // 5. 임계 영역 탈출 및 락 해제
    pthread_mutex_unlock(&(queue->lock));

    return 0;
}

void close_queue_manager(void)
{
    if (g_queue == NULL) return;

    // 각 큐의 뮤텍스 자원 해제
    for (uint32_t i = 0; i < g_queue_count; i++)
    {
        pthread_mutex_destroy(&(g_queue[i].lock));
    }

    free(g_queue);
    g_queue = NULL;
    g_queue_count = 0;

    LOG_INFO("Queue manager closed successfully.");
}
