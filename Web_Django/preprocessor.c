#include "preprocessor.h"

/**
 * @brief 전처리기 초기화
 * @details 현재는 특별한 자원 할당이 없으나, 향후 Regex 컴파일 등을 위해 구조 유지
 */
int init_preprocessor(void) 
{
    // 현재는 로그만 남기고 성공 리턴
    LOG_INFO("Preprocessor: Initialized (Static analysis mode).");
    return 0;
}

/**
 * @brief 전처리기 자원 해제
 */
void free_preprocessor(void)
{
    // 해제할 자원(Regex 등)이 생기면 여기서 처리
    LOG_INFO("Preprocessor: Cleaned up.");
}
// typedef struct CapturedPacket
// {
//     struct pcap_pkthdr header;                              // 패킷 메타데이터 (시간, 길이 등)
//     unsigned char data[MAX_PACKET_SIZE];                    // 실제 패킷 데이터
//     uint32_t captured_len;                                  // 실제 복사된 데이터 크기
// } CapturedPacket;
int parse_packet_header(CapturedPacket* pkt, PacketHeaders* out_hdrs)
{
    if (pkt == NULL || out_hdrs == NULL || pkt->data == NULL)
    {
        LOG_ERROR("Invalid argument");
        return -1;
    }
    
    out_hdrs->ether_h = (struct ether_header*)(pkt->data);
    
    if (ntohs(out_hdrs->ether_h->ether_type) != ETHERTYPE_IP)
        return 1;

    int header_offset = ETH_HLEN;
    out_hdrs->ip_h = (struct ip*)(pkt->data + header_offset);
    if (out_hdrs->ip_h->ip_v != IPVERSION || out_hdrs->ip_h->ip_p != IPPROTO_TCP)
        return 1;

    int ip_header_len = out_hdrs->ip_h->ip_hl * 4;
    if (ip_header_len < 20)
        return 1;

    header_offset += ip_header_len;
    out_hdrs->tcp_h = (struct tcphdr*)(pkt->data + header_offset);
    if (ntohs(out_hdrs->tcp_h->th_dport) != 80)
        return 1;
    
    int tcp_header_len = out_hdrs->tcp_h->th_off * 4;

    out_hdrs->payload = pkt->data + header_offset + tcp_header_len;
    out_hdrs->payload_len = ntohs(out_hdrs->ip_h->ip_len) - ip_header_len - tcp_header_len;
    out_hdrs->captured_len = pkt->captured_len;

    if (out_hdrs->payload_len < 5)
        return 1;

    return 0;
}

int get_domain(PacketHeaders* hdrs, ParseMeta* meta)
{
    if (hdrs == NULL || meta == NULL || hdrs->payload == NULL)
    {
        LOG_ERROR("Invalid argument");
        return -1;
    }

    if (memcmp(hdrs->payload, "GET ", 4) != 0)
        return 1;

    const unsigned char* host_start = (unsigned char*)memmem(hdrs->payload, (size_t)hdrs->payload_len, "Host: ", 6);
    if (host_start == NULL)
        return 1;

    const unsigned char* domain_start = host_start + 6;
    int remaining_len = hdrs->payload_len - (domain_start - hdrs->payload);

    if (remaining_len <= 0)
        return 1;

    const unsigned char* domain_end = memchr(domain_start, '\r', (size_t)remaining_len);
    if (domain_end == NULL)
        return 1;

    int domain_len = domain_end - domain_start;

    if (domain_len >= 512)
        domain_len = 512;

    memcpy(meta->domain, domain_start, (size_t)domain_len);
    meta->domain[domain_len] = '\0';
    meta->domain_len = domain_len;

    return 0;
}

static void _extract_http_info(unsigned char* payload, uint32_t payload_len, InternalMeta* meta) 
{
    char local_buffer[256] = {0,};
    char local_path[512] = {0,};

    // 0. 비정상 크기 패킷 고려 추출시 범위 제한
    uint32_t search_len = (payload_len > 512) ? 512 : payload_len;

    
    // 1. Host(도메인) 추출 시도
    char* host_ptr = memmem(payload, search_len, "Host: ",6);
    if (host_ptr) 
    {
        strncpy(local_buffer, host_ptr + 6, sizeof(local_buffer) - 1);
        local_buffer[sizeof(local_buffer) - 1] = '\0';
        
        char* end = strpbrk(local_buffer, "\r\n ");    
        if (end) *end = '\0';
    }
    // 2. Host 헤더가 없는 경우: GET 요청 라인의 전체 URL 확인
    // 예: "GET http://naver.com/index.html HTTP/1.0"
    else 
    {
        char* url_start = memmem(payload, search_len, "http://", 7);
        if (url_start) 
        {
            // "http://" (7바이트) 건너뛰고 도메인 시작 지점 지정
            char* domain_start = url_start + 7;
            strncpy(local_buffer, domain_start, sizeof(local_buffer) - 1);
            local_buffer[sizeof(local_buffer) - 1] = '\0';

            // 도메인이 끝나는 지점('/', 공백, 또는 줄바꿈) 찾기
            char* end = strpbrk(local_buffer, "/\r\n ");
            if (end) *end = '\0';
        }
    }

    // 추출된 도메인이 있다면 저장 (이미 있는 도메인 정규화는 policy_checker에서 수행)
    if (local_buffer[0] != '\0') 
    {
        strncpy(meta->domain, local_buffer, sizeof(meta->domain) - 1);
        meta->domain[sizeof(meta->domain) - 1] = '\0';
    }

    // 3. GET 패킷("GET /index.html HTTP/1.1")의 Path 추출 (안전한 공백 검색)
    char* first_space = strchr((char*)payload, ' ');
    if (first_space) 
    {
        char* path_start = first_space + 1;
        
        // 만약 경로 시작이 http:// 로 시작한다면 도메인 이후의 '/' 위치를 찾아야 함
        if (strncmp(path_start, "http://", 7) == 0) 
        {
            char* next_slash = strchr(path_start + 7, '/');
            if (next_slash) path_start = next_slash;
        }

        // 하위 경로 시작 포인터 기록
        meta->raw_path_ptr = path_start;

        char* path_end = strchr(path_start, ' ');
        if (path_end && (path_end > path_start)) 
        {
            size_t path_len = path_end - path_start;
            if (path_len >= sizeof(local_path)) path_len = sizeof(local_path) - 1;

            memcpy(local_path, path_start, path_len);
            local_path[path_len] = '\0';
            
            // 전체 URL 조립 (최종 로그 및 AI 분석용)
            snprintf(meta->request_url, sizeof(meta->request_url), "http://%s%s", 
                     meta->domain[0] ? meta->domain : "unknown", 
                     local_path[0] ? local_path : "/");
        }
    }


}

int parse_http_request(PacketHeaders* hdrs, InternalMeta* out_meta) 
{
    if (hdrs == NULL || out_meta == NULL)
        return -1;

    fill_basic_info(hdrs, out_meta);

    _extract_http_info(hdrs.payload, hdrs.payload_len, meta);

    return 0;   // 분석 성공
}



void fill_basic_info(const PacketHeaders* hdrs, InternalMeta* out_meta) 
{
    // 1. MAC 주소 저장
    memcpy(&out_meta->src_mac, hdrs->eth->ether_shost, sizeof(out_meta->src_mac));
    memcpy(&out_meta->dst_mac, hdrs->eth->ether_dhost, sizeof(out_meta->dst_mac));


    // 2. IP 주소 저장 (uint32_t 방식, Network Byte Order 유지)
    out_meta->src_ip = hdrs->ip->ip_src.s_addr;
    out_meta->dst_ip = hdrs->ip->ip_dst.s_addr;

    // 3. 포트 번호 저장 (Network Byte Order -> Host Byte Order)
    out_meta->src_port = ntohs(hdrs->tcp->th_sport);
    out_meta->dst_port = ntohs(hdrs->tcp->th_dport);
 
    // 4. 프로토콜 (TCP=6), ttl 저장
    out_meta->protocol = hdrs->ip->ip_p; 
    out_meta->ttl = hdrs->ip->ip_ttl;

    // 5. 차단 패킷용 데이터 저장
    out_meta->seq = ntohl(hdrs->tcp->th_seq);
    out_meta->ack_seq = ntohl(hdrs->tcp->th_ack);
    out_meta->window = ntohs(hdrs->tcp->th_win);
    out_meta->req_payload_len = hdrs->payload_len;
}

/**
 * @brief 정수로 유지되던 정보 데이터를 문자열로 변환 후 저장
 * @param internal 정수형으로 저장된 데이터 구조체
 * @param parse 문자열 변환 후 db데이터와 매칭한 구조체
 * @return int 0: 변환 성공 , -1: 구조체 데이터 이상으로 실패
 */
int convert_to_parse_meta(const InternalMeta* internal , ParseMeta* parse)
{
    if (!internal || !parse) return -1;

     // 1. ParseMeta 구조체 전체 초기화
     memset(parse, 0, sizeof(ParseMeta));

     // 2. 탐지 시간 정보 저장
     parse->detected_at = internal->ts;

     // 3. IP 주소 변환 (바이너리 -> 문자열 "1.1.1.1")
     struct in_addr s_addr, d_addr;
     s_addr.s_addr = internal->src_ip;
     d_addr.s_addr = internal->dst_ip;
     inet_ntop(AF_INET, &s_addr, parse->src_ip, sizeof(parse->src_ip));
     inet_ntop(AF_INET, &d_addr, parse->dst_ip, sizeof(parse->dst_ip));

     // 4. 포트 및 프로토콜 정보 (int형으로 변환)
     parse->src_port = (int)internal->src_port;
     parse->dst_port = (int)internal->dst_port;
     parse->protocol = internal->protocol;
     parse->ttl = internal->ttl;

     // 5. MAC 주소 변환 (6바이트 -> "001122aabbcc" + \0 =13자, 16진수 문자열)
     // snprintf 결과가 sizeof(parse->src_mac)과 다르면 포맷이나 버퍼 크기에 문제
    if ( (int)sizeof(parse->src_mac) <= snprintf(parse->src_mac, sizeof(parse->src_mac), "%02x%02x%02x%02x%02x%02x",
        internal->src_mac.ether_addr_octet[0], internal->src_mac.ether_addr_octet[1],
        internal->src_mac.ether_addr_octet[2], internal->src_mac.ether_addr_octet[3],
        internal->src_mac.ether_addr_octet[4], internal->src_mac.ether_addr_octet[5])) 
    {
        LOG_ERROR("Source MAC 주소 변환 중 버퍼 부족 발생");
    }

    if ( (int)sizeof(parse->dst_mac) <= snprintf(parse->dst_mac, sizeof(parse->dst_mac), "%02x%02x%02x%02x%02x%02x",
        internal->dst_mac.ether_addr_octet[0], internal->dst_mac.ether_addr_octet[1],
        internal->dst_mac.ether_addr_octet[2], internal->dst_mac.ether_addr_octet[3],
        internal->dst_mac.ether_addr_octet[4], internal->dst_mac.ether_addr_octet[5])) 
    {
        LOG_ERROR("Dest MAC 주소 변환 중 버퍼 부족 발생");
    }

     // 6. 도메인 및 URL 정보 복사 ( 데이터 있는 경우만 )
     if (internal->domain[0] != '\0') 
     {
        int real_len = snprintf(parse->domain, sizeof(parse->domain), "%s", internal->domain);
        if (real_len >= (int)sizeof(parse->domain))
        {
            // 변수 할당으로 디버깅시 확인 가능
            LOG_ERROR("도메인 문자열이 버퍼 크기를 초과하여 잘렸습니다.");
        }
     }
     if (internal->request_url[0] != '\0') 
     {
        //strncpy(parse->request_url, internal->request_url, sizeof(parse->request_url) - 1);
        if( (int)sizeof(parse->request_url) <= snprintf(parse->request_url, sizeof(parse->request_url), "%s", internal->request_url))
        {
            LOG_ERROR("전체url 문자열이 버퍼 크기를 초과하여 잘렸습니다.(의도적인 버퍼 오버플로우 공격 등 의심)");
        }
     }
     parse->raw_path_ptr = internal->raw_path_ptr;

     return 0;
}