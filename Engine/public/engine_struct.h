#pragma once
#include <pcap.h>
#include <pthread.h>
#include <stdatomic.h>
#include <sys/socket.h>
#include <regex.h>

#define DETECTION_THREAD_SIZE   3
#define MAX_SLOT_SIZE           30
#define MAX_PACKET_SIZE         1700
#define MAX_DOMAIN_LEN          512
#define MAX_PAYLOAD_SIZE        1600
#define POLICY_TABLE_SIZE       10007
#define MAX_LOG_SLOT_SIZE       512

/**
 * @brief 캡처된 패킷 정보를 임시로 보관하는 구조체
 */
typedef struct CapturedPacket
{
    struct pcap_pkthdr header;                              // 패킷 메타데이터 (시간, 길이 등)
    unsigned char data[MAX_PACKET_SIZE];                    // 실제 패킷 데이터
    uint32_t captured_len;                                  // 실제 복사된 데이터 크기
} CapturedPacket;

/**
 * @struct PacketQueue
 * @brief 수집된 패킷을 분석 스레드로 전달하기 위한 스레드 안전(Thread-safe) 원형 큐
 * * @note 이 구조체는 packet_manager(수집 스레드)가 패킷을 넣고, 
 * detection_manager(분석 스레드)가 패킷을 꺼내는 '생산자-소비자' 패턴의 매개체 역할을 합니다.
 */
typedef struct PacketQueue
{
    CapturedPacket slots[MAX_SLOT_SIZE];                    // 패킷 데이터가 저장되는 실제 공간 (버퍼)
    uint32_t front;                                         // 분석 스레드가 패킷을 꺼낼 위치 (소비자)
    uint32_t rear;                                          // 수집 스레드가 패킷을 넣을 위치 (생산자)
    uint32_t count;                                         // 큐에 현재 쌓여 있는 패킷의 총 개수
    pthread_mutex_t lock;                                   // 큐 데이터 보호를 위한 뮤텍스
} PacketQueue;

/**
 * @brief 엔진의 핵심 자원을 관리하는 내부 구조체
 */
typedef struct EngineContext
{
    pthread_t detection_thread[DETECTION_THREAD_SIZE];      // 분석 스레드들
    int detection_thread_num;                               // 분석 스레드 갯수
} EngineContext;

/**
 * @brief 전달용 구조체
 */
typedef struct {
    int thread_num;          // 각 워커의 고유 번호
    atomic_int* run_status;  // 종료 플래그
} DetectionThreadArg;

typedef struct PacketHeaders 
{
    struct ether_header* ether_h;
    struct ip* ip_h;
    struct tcphdr* tcp_h;
    unsigned char* payload;
    int payload_len;
    uint32_t captured_len;
} PacketHeaders;

// /**
//  * @brief 시스템 내부 처리용 바이너리 구조체
//  * @details 
//  * - 용도: 전처리기(Preprocessor) -> 탐지엔진 -> 차단빌더 간 데이터 전달
//  * - CPU처리속도, 메모리 효율상 IP,MAC등 바이너리 형태 유지
//  * - TCP패킷 조립 위해 Seq/Ack 호스트 바이트 오더로 변환 후 저장
//  * -  TODO: 큰 자료형부터 작은 자료형 순서대로 정렬 최적화
//  */
// typedef struct InternalMeta{
    
//     uint32_t src_ip;            /**< 소스 IP (Binary) */
//     uint32_t dst_ip;            /**< 목적지 IP (Binary) */
//     uint16_t src_port;          /**< 소스 포트 */
//     uint16_t dst_port;          /**< 목적지 포트 */
//     uint8_t protocol;           /**< 프로토콜 타입 (TCP=6) */
//     uint8_t ttl;                /**< IP TTL */

//     // MAC 주소 6바이트 바이너리 구조체 (ether_addr: netinet/ether.h 호환)
//     struct ether_addr src_mac;  /**< 소스 MAC 주소 */
//     struct ether_addr dst_mac;  /**< 목적지 MAC 주소 */

//     /* HTTP 분석 정보 */
//     char domain[512];            /**< 추출된 Host 도메인 */
//     char request_url[1024];      /**< 전체 HTTP GET URL */
//     char* raw_path_ptr;          /**< 원본 패킷 페이로드 내 하위 경로 시작 지점 포인터 */

//     /* 탐지 및 조치 (DB의 tinyint 및 decimal 대응) */
//     uint8_t matched_type;         /**< 탐지 유형 (White/Black/AI) */
//     uint8_t action_taken;         /**< 1:안전, 2:경고, 3:차단 (DB 정의 일치) */
//     float ai_score;               /**< AI 분석 점수  decimal(3,2) 대응 */

//     /* TCP 세션 제어 정보 (차단 응답 생성용) */
//     uint32_t seq;                 /**< 상대방의 순서 번호 */
//     uint32_t ack_seq;             /**< 상대방의 확인 번호 */
//     uint16_t window;              /**< 상대방의 윈도우 크기 유지 */
//     uint32_t req_payload_len;     /**< 다음 Ack 번호 계산용 */

    
// } InternalMeta;



/**
 * @brief 외부 출력 및 DB 저장용 문자열 구조체
 * @details 
 * - 용도: 탐지엔진 -> DB 저장 모듈(MariaDB) / 로그 파일 기록
 * - DB 스키마 규격 대응 문자열 중심 데이터 구성
 * - convert_to_parse_meta()로 InternalMeta로부터 생성
 */
typedef struct {
    /* 1. 시스템 관리 정보 (log_id는 DB auto_increment이므로 생략) */
    struct timeval detected_at;     /**< DB: datetime (탐지 시간) */

    /* 2. 패킷 기본 정보 (5-tuple) */
    char src_ip[46];                /**< DB: varchar(45) (예:111.111.111.111)- IPv6 대응 가능 크기 */
    char dst_ip[46];                /**< DB: varchar(45) */
    int src_port;                   /**< DB: int */
    int dst_port;                   /**< DB: int */
    uint8_t protocol;               /**< DB: tinyint (6:TCP, 17:UDP) */
    uint8_t ttl;                    /**< DB: tinyint */

    /* 3. 탐지 및 정책 정보 */
    uint8_t matched_type;           /**< DB: tinyint (1:화이트, 2:블랙, 3:ai) 초기화 기본값 0 */
    char policy_id[13];             /**< DB: char(12) + \0 */
    uint8_t action_taken;           /**< DB: tinyint (1:안전, 2:경고, 3:차단) 초기화 기본값 0 */

    /* 4. AI 분석 결과 정보 */
    char ai_version[21];             /**< DB: varchar(20) + \0 */
    double ai_score;                 /**< DB: decimal(3,2) - 예: 0.85 초기화 기본값 0 */
    double threshold;                /**< DB: decimal(3,2) - 차단 임계값 */

    /* 5. 상세 콘텐츠 정보 */
    char domain[513];               /**< DB: varchar(512) + \0 */
    int domain_len;                 // www. 를 뺀 domain 길이
    int is_use_www;                 // www. 를 사용해서 접근하였는가 맞으면 1, 아니면 0
    char path[1024];                // GET, POST 등 뒤에 오는 path 저장
    int path_len;
    char request_url[2048];         /**< DB: text - URL은 길 수 있으므로 넉넉히 할당 */
    char src_mac[18];               /**< DB: char(17) + \0 (예: "00:11:22:33:44:55") */
    char dst_mac[18];               /**< DB: char(17) + \0 */
    char description[1024];         /**< DB: text */
} ParseMeta;

typedef enum POLICYRESULT
{
    POLICY_UNKNOWN = 0,     // 알 수 없음
    POLICY_SAFE,            // 안전
    POLICY_WARNING,         // 경고
    POLICY_BLOCK,           // 차단
    POLICY_END              // 도메인 전송 문제있는경우 에러or포문쓸때 4개만
} POLICYRESULT;

typedef struct PolicyNode
{
    char  Node_ID[13];
    char* domain;
    POLICYRESULT action;
    int schedule_idx;
    struct PolicyNode* next;
} PolicyNode;

typedef struct RegexNode
{
    char  Node_ID[13];
    char* pattern_str;
    regex_t regex;
    POLICYRESULT action;
    int schedule_idx;
    struct RegexNode* next;
} RegexNode;

typedef enum DATE
{
    DATE_INIT = 0,
    DATE_SUN = 1 << 0,
    DATE_MON = 1 << 1,
    DATE_TUE = 1 << 2,
    DATE_WED = 1 << 3,
    DATE_THU = 1 << 4,
    DATE_FRI = 1 << 5,
    DATE_SAT = 1 << 6
} DATE;

typedef struct TimeZone
{
    char timezone_id[9];
    int  start_time;        // ex 0:00 -> 0, 1:20 -> 120, 14:10 -> 1410, 23:59 -> 2359
    int  end_time;          // 100으로 나눈 나머지 = 분, 몫 = 시간
    char days_of_week;      // 일 = 1 << 0, 월 = 1 << 1, ... , 토 = 1 << 6
} TimeZone;

typedef struct PolicyData
{
    PolicyNode* white_domain_list[POLICY_TABLE_SIZE];
    PolicyNode* white_start_pointer;

    PolicyNode* black_domain_list[POLICY_TABLE_SIZE];
    PolicyNode* black_start_pointer;

    RegexNode*  regex_list;
    RegexNode*  regex_start_pointer;

    TimeZone*   timezone_list;
    TimeZone*   timezone_start_pointer;
    int         timezone_cnt;
    
    atomic_int  ref_cnt;
} PolicyData;

typedef struct LogQueue
{
    ParseMeta log_list[MAX_LOG_SLOT_SIZE];
    uint32_t front;
    uint32_t rear;
    pthread_mutex_t lock;
    pthread_cond_t cond_data_available;
} LogQueue;