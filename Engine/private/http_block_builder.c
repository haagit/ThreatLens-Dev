/**
 * @file http_block_builder.c
 * @brief 위험 사이트 접속 시 차단 안내 페이지를 송신하는 모듈
 */
#include "http_block_builder.h"

/**
 * @brief 분석된 정보로 차단용 응답 패킷(IP,TCP,HTTP)생성 송신
 * @param meta preprocessor모듈로부터 전달받은 바이너리 패킷 메타 데이터
 * @details 추후 TCP RST 패킷 송신 추가시 헤더 조립 로직 분리
 * @return 0: 성공, -1: 실패
 */
int create_socket(const char* ifname)
{
    if (ifname == NULL)
        return -1;

    int response_socket;
    int enable_ip_hdrincl = 1;

    response_socket = socket(AF_INET, SOCK_RAW, IPPROTO_RAW);
    if (response_socket == -1)
    {
        LOG_ERROR("socket() failed");
        return -1;
    }

    if (setsockopt(response_socket, IPPROTO_IP, IP_HDRINCL, &enable_ip_hdrincl, sizeof(enable_ip_hdrincl)) != 0)
    {
        LOG_ERROR("setsockopt() failed");
        close(response_socket);
        return -1;
    }

    if (setsockopt(response_socket, SOL_SOCKET, SO_BINDTODEVICE, ifname, strlen(ifname) + 1) != 0)
    {
        LOG_ERROR("setsockopt() failed");
        close(response_socket);
        return -1;
    }

    return response_socket;
}

int send_http_block_packet(ParseMeta* meta, PacketHeaders* hdrs, int client_socket, int server_socket)
{
    if (meta == NULL || hdrs == NULL || client_socket < 1 || server_socket < 1)
    {
        LOG_ERROR("Invalid value [ meta (%p), hdrs (%p), client_socket (%d), server_socket (%d)]", meta, hdrs, client_socket, server_socket);
        return -1;
    }

    if (send_to_client(meta, hdrs, client_socket) == -1)
    {
        LOG_ERROR("send_to_client() failed");
        return -1;
    }

    if (send_to_server(hdrs, server_socket) == -1)
    {
        LOG_ERROR("send_to_server() fialed");
        return -1;
    }
    
    return 0;
}

int send_to_client(ParseMeta* meta, PacketHeaders* hdrs, int client_socket)
{
    if (meta == NULL || hdrs == NULL || client_socket < 1)
    {
        LOG_ERROR("Invalid value [ meta (%p), hdrs (%p), client_socket (%d) ]", meta, hdrs, client_socket);
        return -1;
    }

    char http_payload[MAX_PAYLOAD_SIZE];
    int http_len = build_warning_http_payload(http_payload, meta);
    if (http_len == -1)
    {
        LOG_ERROR("build_waring_http_payload failed");
        return -1;
    }

    int seq = cal_sequence(hdrs);

    // tcp 헤더 작성 (-> 사용자) 
    struct tcphdr packet_tcp = {0};
    packet_tcp.th_sport = hdrs->tcp_h->th_dport;
    packet_tcp.th_dport = hdrs->tcp_h->th_sport;
    packet_tcp.th_seq = hdrs->tcp_h->th_ack;
    packet_tcp.th_ack = htonl(ntohl(hdrs->tcp_h->th_seq) + seq);
    packet_tcp.th_off = 5;
    packet_tcp.th_flags = TH_ACK | TH_FIN;
    packet_tcp.th_win = hdrs->tcp_h->th_win;
    packet_tcp.th_urp = 0;

    // ip 헤더 작성 (-> 사용자)
    struct ip packet_ip = {0};
    packet_ip.ip_hl = 5;
    packet_ip.ip_v = IPVERSION;
    packet_ip.ip_tos = 0;
    packet_ip.ip_id = 0;
    packet_ip.ip_off = 0;
    packet_ip.ip_len = htons((uint16_t)(sizeof(struct ip) + sizeof(struct tcphdr) + http_len));
    packet_ip.ip_ttl = 64;
    packet_ip.ip_p = IPPROTO_TCP;
    packet_ip.ip_src = hdrs->ip_h->ip_dst;
    packet_ip.ip_dst = hdrs->ip_h->ip_src;

    packet_ip.ip_sum = 0;
    packet_ip.ip_sum = checksum16(&packet_ip, sizeof(struct ip));
    packet_tcp.th_sum = 0;
    packet_tcp.th_sum = tcp_checksum_strict(&packet_ip, &packet_tcp, (uint8_t*)http_payload, (size_t)http_len);

    // 패킷 조합 (-> 사용자)
    unsigned char user_packet[MAX_PACKET_SIZE] = {0};
    int offset = 0;

    memcpy(user_packet, &packet_ip, sizeof(struct ip));
    offset += sizeof(struct ip);

    memcpy(user_packet + offset, &packet_tcp, sizeof(struct tcphdr));
    offset += sizeof(struct tcphdr);

    memcpy(user_packet + offset, http_payload, http_len);
    offset += http_len;

    // 소켓 주소 설정 (-> 사용자)
    struct sockaddr_in dst_addr = {0};
    dst_addr.sin_family = AF_INET;
    dst_addr.sin_port = packet_tcp.th_sport;
    dst_addr.sin_addr = packet_ip.ip_dst;

    // 소켓 송신 (-> 사용자)
    int result = sendto(client_socket, user_packet, (size_t)offset, MSG_NOSIGNAL, (struct sockaddr*)&dst_addr, sizeof(dst_addr));
    if (result < 0)
    {
        LOG_ERROR("sendto() faield (%d)", result);
    }

    return 0;
}

int send_to_server(PacketHeaders *hdrs, int server_socket)
{
    if (hdrs == NULL || server_socket < 1)
    {
        LOG_ERROR("Invalid value [ hdrs (%p), client_socket (%d) ]", hdrs, server_socket);
        return -1;
    }

    int seq = cal_sequence(hdrs);

    // tcp 헤더 작성 (-> 서버) 
    struct tcphdr packet_tcp = {0};
    packet_tcp.th_sport = hdrs->tcp_h->th_sport;
    packet_tcp.th_dport = hdrs->tcp_h->th_dport;
    packet_tcp.th_seq = htonl(ntohl(hdrs->tcp_h->th_seq) + seq);
    packet_tcp.th_ack = hdrs->tcp_h->th_ack;
    packet_tcp.th_off = 5;
    packet_tcp.th_flags = TH_RST | TH_ACK;
    packet_tcp.th_win = hdrs->tcp_h->th_win;
    packet_tcp.th_urp = 0;

    // ip 헤더 작성 (-> 서버)
    struct ip packet_ip = {0};
    packet_ip.ip_hl = 5;
    packet_ip.ip_v = IPVERSION;
    packet_ip.ip_tos = 0;
    packet_ip.ip_id = hdrs->ip_h->ip_id;
    packet_ip.ip_off = 0;
    packet_ip.ip_len = htons((uint16_t)(sizeof(struct ip) + sizeof(struct tcphdr)));
    packet_ip.ip_ttl = 64;
    packet_ip.ip_p = IPPROTO_TCP;
    packet_ip.ip_src = hdrs->ip_h->ip_src;
    packet_ip.ip_dst = hdrs->ip_h->ip_dst;

    packet_ip.ip_sum = 0;
    packet_ip.ip_sum = checksum16(&packet_ip, sizeof(struct ip));
    packet_tcp.th_sum = 0;
    packet_tcp.th_sum = tcp_checksum_strict(&packet_ip, &packet_tcp, NULL, 0);

    // 패킷 조합 (-> 서버)
    unsigned char site_packet[sizeof(struct ip) + sizeof(struct tcphdr)] = {0};

    memcpy(site_packet, &packet_ip, sizeof(struct ip));
    memcpy(site_packet + sizeof(struct ip), &packet_tcp, sizeof(struct tcphdr));

    // 소켓 주소 설정 (-> 서버)
    struct sockaddr_in dst_addr = {0};
    dst_addr.sin_family = AF_INET;
    dst_addr.sin_port = packet_tcp.th_dport;
    dst_addr.sin_addr = packet_ip.ip_dst;

    // 소켓 송신 (-> 서버)
    int result = sendto(server_socket, site_packet, sizeof(site_packet), MSG_NOSIGNAL, (struct sockaddr*)&dst_addr, sizeof(dst_addr));
    if (result < 0)
    {
        LOG_ERROR("sendto() faield (%d)", result);
    }

    return 0;
}

/**
 * @brief 차단 안내용 HTTP Response Payload 생성
 * @param buffer 생성된 문자열을 담을 버퍼
 * @param max_len 버퍼의 최대 크기
 * @param meta 차단된 도메인 정보를 포함한 메타데이터
 * @return int 생성된 전체 문자열의 길이
 */
int build_warning_http_payload(char* buffer, ParseMeta* meta) 
{
    if (buffer == NULL || meta == NULL)
    {
        LOG_ERROR("Invalid value buffer (%p), meta (%p)", buffer, meta);
        return -1;
    }

    time_t now = get_now();
    struct tm* tm_info = gmtime(&now);
    char date_str[64] = {0};
    strftime(date_str, sizeof(date_str), "%a, %d %b %Y %H:%M:%S GMT", tm_info);

    char body[MAX_PAYLOAD_SIZE] = {0};
    int body_len = 0;
    body_len = snprintf(body, MAX_PAYLOAD_SIZE,
        "<html>"
        "<head><meta charset=\"UTF-8\"><title>Access Denied</title></head>"
        "<body style=\"text-align:center; padding-top:100px; font-family:sans-serif; background-color:#f8f9fa;\">"
        "<div style=\"display:inline-block; padding:40px; border:2px solid red; background:white; border-radius:10px; box-shadow: 0 4px 15px rgba(0,0,0,0.2);\">"
        "<h1 style=\"color:#d9534f; font-size:40px; margin-bottom:10px;\">⚠️ ACCESS DENIED</h1>"
        "<h2 style=\"color:#333;\">ThreatLens Security Alert</h2>"
        "<hr style=\"border:1px solid #eee;\">"
        "<p style=\"font-size:18px;\">The site (<b>%s</b>) you are trying to access has been blocked.</p>"
        "<p style=\"color:#666;\">If you believe this is an error, please contact your administrator.</p>"
        "<p style=\"color:gray; font-size:12px; margin-top:30px;\">Timestamp: %s</p>"
        "</div>"
        "</body>"
        "</html>",
        meta->domain,
        date_str
    );

    int total_len = 0;
    total_len = snprintf(buffer, MAX_PAYLOAD_SIZE,
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: text/html; charset=UTF-8\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n\r\n"
        "%s",
        body_len, body
    );

    // 전체 버퍼 체크
    if (total_len < 0 || total_len >= MAX_PAYLOAD_SIZE)
    {
        LOG_ERROR("HTTP 전체 페이로드 버퍼 크기 초과");
        return -1;
    }

    return total_len;
}

int cal_sequence(PacketHeaders *hdrs)
{
    if (hdrs == NULL)
    {
        LOG_ERROR("hdrs is NULL");
        return -1;
    }

    int seq = hdrs->payload_len;
    if (hdrs->tcp_h->th_flags & TH_SYN)
        seq += 1;
    if (hdrs->tcp_h->th_flags & TH_FIN)
        seq += 1;

    return seq;
}

uint16_t checksum16(const void* data, size_t len)
{
    const uint16_t* p = (const uint16_t*)data;
    uint32_t sum = 0;

    while (len > 1)
    {
        sum += *p++;
        len -= 2;
    }

    if (len == 1)
    {
        sum += *(const uint8_t *)p;
    }

    while (sum >> 16)
    {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }

    return (uint16_t)(~sum);
}

/**
 * @brief TCP 가상 헤더 포함 정밀 체크섬 계산
 * @details 가상헤더 + TCP헤더 + HTTP 데이터(payload) 합 에 대한 1의 보수계산
 */
uint16_t tcp_checksum_strict(const struct ip* ip_h, const struct tcphdr* tcp_h, const uint8_t* payload, size_t payload_len)
{
    // TCP Pseudo Header 가상 헤더 (들어가는 길이는 반드시 네트워크 바이트 순서)
    struct {
        uint32_t src;
        uint32_t dst;
        uint8_t  zero;
        uint8_t  proto;
        uint16_t tcp_len;
    } __attribute__((packed)) ph; // 패딩방지 __attribute__((packed)) 추가

    ph.src = ip_h->ip_src.s_addr;  // network order 그대로 (바이트로 취급)
    ph.dst = ip_h->ip_dst.s_addr;
    ph.zero = 0;
    ph.proto = IPPROTO_TCP;
    ph.tcp_len = htons((uint16_t)(sizeof(struct tcphdr) + payload_len));

    // pseudo + tcp header + payload 를 연속 버퍼로 만들어 계산
    uint8_t buf[sizeof(ph) + sizeof(struct tcphdr) + MAX_PAYLOAD_SIZE]; // payload 최대치에 맞춰 조절
    size_t off = 0;

    memcpy(buf + off, &ph, sizeof(ph)); 
    off += sizeof(ph);

    // tcp header는 check=0인 상태여야 함
    memcpy(buf + off, tcp_h, sizeof(struct tcphdr)); 
    off += sizeof(struct tcphdr);

    if (payload != NULL && payload_len > 0)
    {
        memcpy(buf + off, payload, payload_len);
        off += payload_len;
    }

    // payload 길이가 홀수면 0 패딩(체크섬 규칙)
    // 전체 길이가 홀수면 끝에 0을 하나 붙여서 
    // 16비트(2바이트) 단위로 계산 (인터넷 알고리즘의 필수 규칙)
    if (off & 1)
        buf[off++] = 0;

    return checksum16(buf, off);
}