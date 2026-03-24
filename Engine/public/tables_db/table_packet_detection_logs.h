
#pragma once

// #ifndef PACKET_DETECTION_LOGS_H
// #define PACKET_DETECTION_LOGS_H

#include "db_function.h" // ColumnMapping, TableSchema 타입 사용
#include "column_validation.h"

// TablePacketDetectionLog 구조체 예시
typedef struct {
    long long log_id;           // BIGINT AUTO_INCREMENT
    char detected_at[27];       // DATETIME(6) (YYYY-MM-DD HH:MM:SS.ffffff)
    char src_ip[46];
    char dst_ip[46];
    int src_port;
    int dst_port;
    unsigned char protocol;
    unsigned char ttl;          // unsigned char 코드 적용 ( 플러그 추가하여 true로 값을 사용 )
    unsigned char matched_type;
    char policy_id[13];
    unsigned char action_taken;
    char ai_version[21];
    double ai_score;
    double threshold;
    char domain[513];
    char *request_url;          // TEXT → 동적 할당
    char src_mac[18];
    char dst_mac[18];
    char *description;          // TEXT → 동적 할당
} TablePacketDetectionLog;

extern TableSchema packet_detection_logs_schema;

// 동적 할당된 필드 메모리 해제
void clear_struct_packet_detection_log(TablePacketDetectionLog *log);

// ====== 각 필드별 Setter 함수들 (타입 세이프 + 검증) ======
// 다음과 같이 사용:
//   TablePacketDetectionLog cond;
//   memset(&cond, 0, sizeof(cond));
//   if (!set_packet_detection_log_policy_id(&cond, "b00000000003")) {
//       printf("정책 ID가 유효하지 않습니다\\n");
//       return;
//   }
// 반환값: true = 검증 성공 및 저장, false = 검증 실패

static inline bool set_packet_detection_log_log_id(TablePacketDetectionLog *log, long long value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'log_id' is NULL.");
        return false;
    }
    log->log_id = value;
    return true;
}

static inline bool set_packet_detection_log_detected_at(TablePacketDetectionLog *log, const char *value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'detected_at' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for detected_at is NULL.");
        return false;
    }
    if (!validate_datetime(value)) {
        LOG_ERROR("Validation failed for detected_at: Invalid value '%s'", value);
        return false;
    }
    strncpy(log->detected_at, value, sizeof(log->detected_at) - 1);
    log->detected_at[sizeof(log->detected_at) - 1] = '\0';
    return true;
}

static inline bool set_packet_detection_log_src_ip(TablePacketDetectionLog *log, const char *value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'src_ip' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for src_ip is NULL.");
        return false;
    }
    if (!validate_ip_address(value)) {
        LOG_ERROR("Validation failed for src_ip: Invalid value '%s'", value);
        return false;
    }
    strncpy(log->src_ip, value, sizeof(log->src_ip) - 1);
    log->src_ip[sizeof(log->src_ip) - 1] = '\0';
    return true;
}

static inline bool set_packet_detection_log_dst_ip(TablePacketDetectionLog *log, const char *value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'dst_ip' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for dst_ip is NULL.");
        return false;
    }
    if (!validate_ip_address(value)) {
        LOG_ERROR("Validation failed for dst_ip: Invalid value '%s'", value);
        return false;
    }
    strncpy(log->dst_ip, value, sizeof(log->dst_ip) - 1);
    log->dst_ip[sizeof(log->dst_ip) - 1] = '\0';
    return true;
}

static inline bool set_packet_detection_log_src_port(TablePacketDetectionLog *log, int value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'src_port' is NULL.");
        return false;
    }
    if (!validate_port(value)) {
        LOG_ERROR("Validation failed for src_port: Invalid value '%d'", value);
        return false;
    }
    log->src_port = value;
    return true;
}

static inline bool set_packet_detection_log_dst_port(TablePacketDetectionLog *log, int value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'dst_port' is NULL.");
        return false;
    }
    if (!validate_port(value)) {
        LOG_ERROR("Validation failed for dst_port: Invalid value '%d'", value);
        return false;
    }
    log->dst_port = value;
    return true;
}

static inline bool set_packet_detection_log_protocol(TablePacketDetectionLog *log, unsigned char value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'protocol' is NULL.");
        return false;
    }
    if (!validate_unsigned_byte(value)) {
        LOG_ERROR("Validation failed for protocol: Invalid value '%hhu'", value);
        return false;
    }
    log->protocol = value;
    return true;
}

static inline bool set_packet_detection_log_ttl(TablePacketDetectionLog *log, unsigned char value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'ttl' is NULL.");
        return false;
    }
    if (!validate_unsigned_byte(value)) {
        LOG_ERROR("Validation failed for ttl: Invalid value '%hhu'", value);
        return false;
    }
    log->ttl = value;
    return true;
}

static inline bool set_packet_detection_log_matched_type(TablePacketDetectionLog *log, unsigned char value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'matched_type' is NULL.");
        return false;
    }
    if (!validate_unsigned_byte(value)) {
        LOG_ERROR("Validation failed for matched_type: Invalid value '%hhu'", value);
        return false;
    }
    log->matched_type = value;
    return true;
}

static inline bool set_packet_detection_log_policy_id(TablePacketDetectionLog *log, const char *value) {
    if (!log)
    {
        LOG_ERROR("Input log structure for 'policy_id' is NULL.");
        return false;
    }
    // NULL 허용
    if (value == NULL) {
        // LOG_DEBUG( "통과 policy_id is NULL" );
        log->policy_id[0] = '\0';
        return true;
    }

    if (!validate_policy_id(value))
    {
        LOG_ERROR("Validation failed for policy_id: Invalid value '%s'", value);
        return false;
    }
    strncpy(log->policy_id, value, sizeof(log->policy_id) - 1);
    log->policy_id[sizeof(log->policy_id) - 1] = '\0';
    return true;
}

static inline bool set_packet_detection_log_action_taken(TablePacketDetectionLog *log, unsigned char value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'action_taken' is NULL.");
        return false;
    }
    if (!validate_unsigned_byte(value)) {
        LOG_ERROR("Validation failed for action_taken: Invalid value '%hhu'", value);
        return false;
    }
    log->action_taken = value;
    return true;
}

static inline bool set_packet_detection_log_ai_version(TablePacketDetectionLog *log, const char *value) {
    
    if (!log)
    {
        LOG_ERROR("Input log structure for 'ai_version' is NULL.");
        return false;
    }
    // NULL 허용
    if (value == NULL)
    {
        log->ai_version[0] = '\0';
        return true;
    }

    if (!validate_ai_version(value))
    {
        LOG_ERROR("Validation failed for ai_version: Invalid value '%s'", value);
        return false;
    }
    strncpy(log->ai_version, value, sizeof(log->ai_version) - 1);
    log->ai_version[sizeof(log->ai_version) - 1] = '\0';
    return true;
}

static inline bool set_packet_detection_log_ai_score(TablePacketDetectionLog *log, double *value) {
    if (!log)
    {
        LOG_ERROR("Input log structure for 'ai_score' is NULL.");
        return false;
    }

    if (value == NULL)
    {
        // NULL 허용 → 그냥 통과
        return true;
    }

    if (!validate_score_range(*value, 0.0, 100.0))
    {
        LOG_ERROR("Validation failed for ai_score: Invalid value '%f'", *value);
        return false;
    }
    log->ai_score = *value;
    return true;
}

static inline bool set_packet_detection_log_threshold(TablePacketDetectionLog *log, double *value) {
    
    if (!log) {
        LOG_ERROR("Input log structure for 'threshold' is NULL.");
        return false;
    }

    if (value == NULL)
    {
        // NULL 허용 → 그냥 통과
        return true;
    }

    if (!validate_score_range(*value, 0.0, 100.0))
    {
        LOG_ERROR("Validation failed for threshold: Invalid value '%f'", *value);
        return false;
    }
    log->threshold = *value;
    return true;
}

static inline bool set_packet_detection_log_domain(TablePacketDetectionLog *log, const char *value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'domain' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for domain is NULL.");
        return false;
    }
    if (!validate_domain(value)) {
        LOG_ERROR("Validation failed for domain: Invalid value '%s'", value);
        return false;
    }
    strncpy(log->domain, value, sizeof(log->domain) - 1);
    log->domain[sizeof(log->domain) - 1] = '\0';
    return true;
}

static inline bool set_packet_detection_log_request_url(TablePacketDetectionLog *log, const char *value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'request_url' is NULL.");
        return false;
    }
    if (value && !validate_url(value)) {
        LOG_ERROR("Validation failed for request_url: Invalid value '%s'", value);
        return false;
    }
    if (log->request_url) free(log->request_url);
    log->request_url = value ? strdup(value) : NULL;
    if (value && !log->request_url) {
        LOG_ERROR("Memory allocation failed for request_url.");
        return false;
    }
    return true;
}

static inline bool set_packet_detection_log_src_mac(TablePacketDetectionLog *log, const char *value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'src_mac' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for src_mac is NULL.");
        return false;
    }
    if (!validate_mac_address(value)) {
        LOG_ERROR("Validation failed for src_mac: Invalid value '%s'", value);
        return false;
    }
    strncpy(log->src_mac, value, sizeof(log->src_mac) - 1);
    log->src_mac[sizeof(log->src_mac) - 1] = '\0';
    return true;
}

static inline bool set_packet_detection_log_dst_mac(TablePacketDetectionLog *log, const char *value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'dst_mac' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for dst_mac is NULL.");
        return false;
    }
    if (!validate_mac_address(value)) {
        LOG_ERROR("Validation failed for dst_mac: Invalid value '%s'", value);
        return false;
    }
    strncpy(log->dst_mac, value, sizeof(log->dst_mac) - 1);
    log->dst_mac[sizeof(log->dst_mac) - 1] = '\0';
    return true;
}

static inline bool set_packet_detection_log_description(TablePacketDetectionLog *log, const char *value) {

    if (!log) {
        LOG_ERROR("Input log structure for 'description' is NULL.");
        return false;
    }
    if (value && !validate_description(value)) {
        LOG_ERROR("Validation failed for description: Invalid value '%s'", value);
        return false;
    }
    if (log->description) free(log->description);
    log->description = value ? strdup(value) : NULL;
    if (value && !log->description) {
        LOG_ERROR("Memory allocation failed for description.");
        return false;
    }
    return true;
}

// 간편 삽입 헬퍼
bool insert_table_packet_detection_log(MYSQL *conn, const char *insert_sql, TablePacketDetectionLog *log);

// bool insert_normal_packet_detection_log(MYSQL *conn,
//                                         const char *src_ip,
//                                         const char *dst_ip,
//                                         int src_port,
//                                         int dst_port,
//                                         int protocol,
//                                         int ttl,
//                                         int matched_type,
//                                         const char *policy_id,
//                                         int action_taken,
//                                         const char *ai_version,
//                                         double *ai_score,
//                                         double *threshold,
//                                         const char *domain,
//                                         const char *request_url,
//                                         const char *src_mac,
//                                         const char *dst_mac,
//                                         const char *description);

// WHERE 포함 Select/Update/Delete 헬퍼
// opts는 NULL 허용; NULL이면 기본 동작으로 동작함
int select_table_packet_detection_logs( MYSQL *conn,
                                        const char *query,
                                        const TablePacketDetectionLog *cond,
                                        TablePacketDetectionLog **results,
                                        QueryOptions *opts,
                                        MYSQL_FIELD **fields_out,
                                        int *col_count_out );

bool update_table_packet_detection_logs(MYSQL *conn,
                                        const char *query,
                                        const TablePacketDetectionLog *data,
                                        QueryOptions *opts);

bool delete_table_packet_detection_logs(MYSQL *conn,
                                        const char *query,
                                        const TablePacketDetectionLog *cond,
                                        QueryOptions *opts);

// 구조체 초기화 및 검증 헬퍼
bool init_struct_packet_detection_log(TablePacketDetectionLog *log,
                                     const char *src_ip, const char *dst_ip, int src_port, int dst_port,
                                     int protocol, int ttl, int matched_type, const char *policy_id,
                                     int action_taken, const char *ai_version, double *ai_score, double *threshold,
                                     const char *domain, const char *request_url,
                                     const char *src_mac, const char *dst_mac, const char *description);

// #endif
