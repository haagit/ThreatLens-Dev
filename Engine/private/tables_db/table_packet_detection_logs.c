
#include "table_packet_detection_logs.h"
#include "engine_macro.h"

// === 검증 함수들 ===

// DATETIME(6): 문자열 길이 26..27
static bool packet_detection_logs_validate_datetime(const void *value) {
    const char *dt = (const char *)value;
    if (!dt) return false;
    size_t len = strlen(dt);
    return (len >= 26 && len <= 27);
}

// IP: 길이 <= 45, NOT NULL
static bool packet_detection_logs_validate_ip(const void *value) {
    const char *ip = (const char *)value;
    size_t len = strlen(ip);
    return ip && len > 0 && len <= 45;
}

// Port: 1 ~ 65535
static bool packet_detection_logs_validate_port(const void *value) {
    int v = *(int *)value;
    return v > 0 && v <= 65535;
}

// Protocol: 6(TCP), 17(UDP)
static bool packet_detection_logs_validate_protocol(const void *value) {

    unsigned char v = *(unsigned char *)value; // struct에 unsigned char로 정의되어 있으므로 반드시 동일한 형식으로 읽어야 함
    // return (v == 6 || v == 17 );    // tcp / udp
    if( v == 6 || v == 17 )
    {
        return true;
    }   

    LOG_DEBUG("error : protocol 은 6 혹은 17 까지 인데 실제 값은 %d 입니다.", v) ;
    return false;
}

// TTL: 1 ~ 255
static bool packet_detection_logs_validate_ttl(const void *value) {
    unsigned char v = *(unsigned char *)value;
    return v > 0 && v <= 255;
}

// matched_type: 1,2,3
static bool packet_detection_logs_validate_matched_type(const void *value) {

    unsigned char v = *(unsigned char *)value;

    if( v >= 1 && v <= 3 )
    {
        return true;
    }   

    LOG_DEBUG("error : matched_type 은 1 ~ 3 까지 인데 실제 값은 %d 입니다.", v) ;
    return false;
}

// policy_id: NULL 가능, 길이 12
static bool packet_detection_logs_validate_policy_id(const void *value) {
    const char *id = (const char *)value;
    return !id || strlen(id) == 12;
}

// action_taken: 1,2,3
static bool packet_detection_logs_validate_action_taken(const void *value) {
    
    unsigned char v = *(unsigned char *)value;

    if( v >= 1 && v <= 3 )
    {
        return true;
    }   

    LOG_DEBUG("error : action_taken 은 1 ~ 3 까지 인데 실제 값은 %d 입니다.", v) ;
    return false;
}

// ai_version: NULL 가능, 길이 <= 20
static bool packet_detection_logs_validate_ai_version(const void *value) {
    const char *ver = (const char *)value;
    return !ver || strlen(ver) <= 20;
}

// ai_score / threshold: NULL 가능, 0.00 ~ 9.99
static bool packet_detection_logs_validate_score(const void *value) {
    double v = *(double *)value;
    return (v >= 0.0 && v <= 9.99);
}

// domain: NOT NULL, 길이 <= 512
static bool packet_detection_logs_validate_domain(const void *value) {
    const char *d = (const char *)value;
    if (!d) return false;
    size_t len = strlen(d);
    return (len > 0 && len <= 512);
}

// request_url: NOT NULL
static bool packet_detection_logs_validate_request_url(const void *value) {
    const char *u = (const char *)value;
    return u && strlen(u) > 0;
}

// MAC: 정확히 17~18자리
static bool packet_detection_logs_validate_mac(const void *value) {
    const char *m = (const char *)value;
    size_t len = strlen(m);
    return m && (len == 17 || len == 18);
}

// // description: TEXT, NULL 가능, 최대 2048자
// static bool packet_detection_logs_validate_description(const void *value) {
//     // const char *str = (const char *)value;
//     // if (!str) return true;
//     // return strlen(str) <= 2048;
//     return validate_description(value);
// }

// === 컬럼 매핑 ===
static ColumnMapping packet_detection_logs_mappings[] = {
    { "log_id", MYSQL_TYPE_LONGLONG, offsetof(TablePacketDetectionLog, log_id), NULL, false },
    { "detected_at", MYSQL_TYPE_STRING, offsetof(TablePacketDetectionLog, detected_at), packet_detection_logs_validate_datetime, false },
    { "src_ip", MYSQL_TYPE_STRING, offsetof(TablePacketDetectionLog, src_ip), packet_detection_logs_validate_ip, false },
    { "dst_ip", MYSQL_TYPE_STRING, offsetof(TablePacketDetectionLog, dst_ip), packet_detection_logs_validate_ip, false },
    { "src_port", MYSQL_TYPE_LONG, offsetof(TablePacketDetectionLog, src_port), packet_detection_logs_validate_port, false },
    { "dst_port", MYSQL_TYPE_LONG, offsetof(TablePacketDetectionLog, dst_port), packet_detection_logs_validate_port, false },
    { "protocol", MYSQL_TYPE_TINY, offsetof(TablePacketDetectionLog, protocol), packet_detection_logs_validate_protocol, false },
    { "ttl", MYSQL_TYPE_TINY, offsetof(TablePacketDetectionLog, ttl), packet_detection_logs_validate_ttl, false, true },    // unsigned true
    { "matched_type", MYSQL_TYPE_TINY, offsetof(TablePacketDetectionLog, matched_type), packet_detection_logs_validate_matched_type, false },
    { "policy_id", MYSQL_TYPE_STRING, offsetof(TablePacketDetectionLog, policy_id), packet_detection_logs_validate_policy_id, false },
    { "action_taken", MYSQL_TYPE_TINY, offsetof(TablePacketDetectionLog, action_taken), packet_detection_logs_validate_action_taken, false },
    { "ai_version", MYSQL_TYPE_STRING, offsetof(TablePacketDetectionLog, ai_version), packet_detection_logs_validate_ai_version, false },
    { "ai_score", MYSQL_TYPE_DOUBLE, offsetof(TablePacketDetectionLog, ai_score), packet_detection_logs_validate_score, false },
    { "threshold", MYSQL_TYPE_DOUBLE, offsetof(TablePacketDetectionLog, threshold), packet_detection_logs_validate_score, false },
    { "domain", MYSQL_TYPE_STRING, offsetof(TablePacketDetectionLog, domain), packet_detection_logs_validate_domain, false },
    { "request_url", MYSQL_TYPE_STRING, offsetof(TablePacketDetectionLog, request_url), packet_detection_logs_validate_request_url, true },
    { "src_mac", MYSQL_TYPE_STRING, offsetof(TablePacketDetectionLog, src_mac), packet_detection_logs_validate_mac, false },
    { "dst_mac", MYSQL_TYPE_STRING, offsetof(TablePacketDetectionLog, dst_mac), packet_detection_logs_validate_mac, false },
    { "description", MYSQL_TYPE_STRING, offsetof(TablePacketDetectionLog, description), validate_description, true }
};

TableSchema packet_detection_logs_schema = {
    "packet_detection_logs",
    sizeof(packet_detection_logs_mappings)/sizeof(packet_detection_logs_mappings[0]),   // sizeof(packet_detection_columns) / sizeof(ColumnMapping),
    packet_detection_logs_mappings,
    sizeof(TablePacketDetectionLog)
};

void clear_struct_packet_detection_log(TablePacketDetectionLog *log)
{
    
    if (!log) return;

    if (log->request_url)
    {
        free(log->request_url);
        log->request_url = NULL;
    }

    if (log->description)
    {
        free(log->description);
        log->description = NULL;
    }

    // 만약 set_packet_detection_log_* 함수들이 strdup/malloc을 사용한다면
    // 아래와 같이 추가적으로 free() 필요
    // 예: src_ip, dst_ip, policy_id, ai_version, domain 등이 동적 할당이라면
    // (현재는 char 배열로 선언되어 있어서 free 불필요하지만,
    // 추후 포인터로 바뀔 경우를 대비한 패턴)

    /*
    if (log->src_ip) {
        free(log->src_ip);
        log->src_ip = NULL;
    }
    if (log->dst_ip) {
        free(log->dst_ip);
        log->dst_ip = NULL;
    }
    if (log->policy_id) {
        free(log->policy_id);
        log->policy_id = NULL;
    }
    if (log->ai_version) {
        free(log->ai_version);
        log->ai_version = NULL;
    }
    if (log->domain) {
        free(log->domain);
        log->domain = NULL;
    }
    */

    // 구조체 전체를 다시 초기화해도 안전
    // memset(log, 0, sizeof(TablePacketDetectionLog));
}

bool init_struct_packet_detection_log(TablePacketDetectionLog *log,
                                     const char *src_ip, const char *dst_ip, int src_port, int dst_port,
                                     int protocol, int ttl, int matched_type, const char *policy_id,
                                     int action_taken, const char *ai_version, double *ai_score, double *threshold,
                                     const char *domain, const char *request_url,
                                     const char *src_mac, const char *dst_mac, const char *description) {
    
    if (!log) {
        LOG_ERROR("Input log structure is NULL in init_struct_packet_detection_log.");
        return false;
    }

    memset(log, 0, sizeof(TablePacketDetectionLog));

    if (!set_packet_detection_log_src_ip(log, src_ip)) {
        LOG_ERROR("Failed to set src_ip: Invalid value '%s'", src_ip);
        return false;
    }
    if (!set_packet_detection_log_dst_ip(log, dst_ip)) {
        LOG_ERROR("Failed to set dst_ip: Invalid value '%s'", dst_ip);
        return false;
    }
    if (!set_packet_detection_log_src_port(log, src_port)) {
        LOG_ERROR("Failed to set src_port: Invalid value '%d'", src_port);
        return false;
    }
    if (!set_packet_detection_log_dst_port(log, dst_port)) {
        LOG_ERROR("Failed to set dst_port: Invalid value '%d'", dst_port);
        return false;
    }
    if (!set_packet_detection_log_protocol(log, protocol)) {
        LOG_ERROR("Failed to set protocol: Invalid value '%d'", protocol);
        return false;
    }
    if (!set_packet_detection_log_ttl(log, ttl)) {
        LOG_ERROR("Failed to set ttl: Invalid value '%d'", ttl);
        return false;
    }
    if (!set_packet_detection_log_matched_type(log, matched_type)) {
        LOG_ERROR("Failed to set matched_type: Invalid value '%d'", matched_type);
        return false;
    }
    if (!set_packet_detection_log_policy_id(log, policy_id)) {
        LOG_ERROR("Failed to set policy_id: Invalid value '%s'", policy_id);
        return false;
    }
    if (!set_packet_detection_log_action_taken(log, action_taken)) {
        LOG_ERROR("Failed to set action_taken: Invalid value '%d'", action_taken);
        return false;
    }
    if (!set_packet_detection_log_ai_version(log, ai_version)) {
        LOG_ERROR("Failed to set ai_version: Invalid value '%s'", ai_version);
        return false;
    }
    if (!set_packet_detection_log_ai_score(log, ai_score)) {
        LOG_ERROR("Failed to set ai_score: Invalid value '%f'", ai_score);
        return false;
    }
    if (!set_packet_detection_log_threshold(log, threshold)) {
        LOG_ERROR("Failed to set threshold: Invalid value '%f'", threshold);
        return false;
    }
    if (!set_packet_detection_log_domain(log, domain)) {
        LOG_ERROR("Failed to set domain: Invalid value '%s'", domain);
        return false;
    }
    if (!set_packet_detection_log_request_url(log, request_url)) {
        LOG_ERROR("Failed to set request_url: Invalid value '%s'", request_url);
        clear_struct_packet_detection_log(log);
        return false;
    }
    if (!set_packet_detection_log_src_mac(log, src_mac)) {
        LOG_ERROR("Failed to set src_mac: Invalid value '%s'", src_mac);
        clear_struct_packet_detection_log(log); 
        return false;
    }
    if (!set_packet_detection_log_dst_mac(log, dst_mac)) {
        LOG_ERROR("Failed to set dst_mac: Invalid value '%s'", dst_mac);
        clear_struct_packet_detection_log(log);
        return false;
    }
    if (!set_packet_detection_log_description(log, description)) {
        LOG_ERROR("Failed to set description: Invalid value '%s'", description);
        clear_struct_packet_detection_log(log);
        return false;
    }

    return true;
}

// 편의 삽입 함수
bool insert_table_packet_detection_log(MYSQL *conn, const char *insert_sql, TablePacketDetectionLog *log) {
    bool result = insert_table_dynamic(conn, insert_sql, (void *)log, &packet_detection_logs_schema);
    // clear_struct_packet_detection_log(log);
    return result;
}

// bool insert_normal_packet_detection_log(MYSQL *conn,
//                                  const char *src_ip,
//                                  const char *dst_ip,
//                                  int src_port,
//                                  int dst_port,
//                                  int protocol,
//                                  int ttl,
//                                  int matched_type,
//                                  const char *policy_id,
//                                  int action_taken,
//                                  const char *ai_version,
//                                  double *ai_score,
//                                  double *threshold,
//                                  const char *domain,
//                                  const char *request_url,
//                                  const char *src_mac,
//                                  const char *dst_mac,
//                                  const char *description) {
//     TablePacketDetectionLog log;

//     // 구조체 초기화
//     if (!init_struct_packet_detection_log(&log,
//             src_ip, dst_ip, src_port, dst_port, protocol, ttl, matched_type,
//             policy_id, action_taken, ai_version, ai_score, threshold,
//             domain, request_url, src_mac, dst_mac, description)) {
//         LOG_ERROR("TablePacketDetectionLog 구조체 초기화 실패");
//         clear_struct_packet_detection_log(&log);
//         return false;
//     }

//     const char *insert_sql =
//         "INSERT INTO packet_detection_logs (src_ip,dst_ip,src_port,dst_port,protocol,ttl,matched_type,"
//         "policy_id,action_taken,ai_version,ai_score,threshold,domain,request_url,src_mac,dst_mac,description)"
//         "VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)";

//     // INSERT 실행
//     bool result = insert_table_packet_detection_log(conn, insert_sql, &log);
//     if (!result) {
//         LOG_ERROR("packet_detection_log 테이블에 INSERT 쿼리 실행 실패");
//     } else {
//         LOG_INFO("packet_detection_log 테이블에 새 로그가 성공적으로 삽입되었습니다.");
//     }

//     // 구조체 내부 메모리 해제
//     clear_struct_packet_detection_log(&log);

//     return result;
// }

int select_table_packet_detection_logs(MYSQL *conn,
                                     const char *query,
                                     const TablePacketDetectionLog *cond,
                                     TablePacketDetectionLog **results,
                                     QueryOptions *opts,
                                     MYSQL_FIELD **fields_out,
                                     int *col_count_out) {
    return select_table_dynamic(conn,
                                query,
                                &packet_detection_logs_schema,
                                (void *)cond,
                                (void **)results,
                                opts,
                                fields_out,
                                col_count_out);
}

bool update_table_packet_detection_logs(MYSQL *conn,
                                        const char *query,
                                        const TablePacketDetectionLog *data,
                                        QueryOptions *opts) {
    return update_table_dynamic(conn, query, (void *)data, &packet_detection_logs_schema,
                                opts);
}

bool delete_table_packet_detection_logs(MYSQL *conn,
                                        const char *query,
                                        const TablePacketDetectionLog *cond,
                                        QueryOptions *opts) {
    return delete_table_dynamic(conn, query, (void *)cond, &packet_detection_logs_schema,
                                opts);
}