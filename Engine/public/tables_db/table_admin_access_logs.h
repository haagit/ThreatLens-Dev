
// admin_access_logs.h

#pragma once

// #ifndef ADMIN_ACCESS_LOGS_H
// #define ADMIN_ACCESS_LOGS_H

#include "db_function.h" // ColumnMapping, TableSchema 타입 사용
#include "column_validation.h"
#include "engine_macro.h"

typedef struct {
    long long id;           // BIGINT PK
    char login_id[151];     // VARCHAR(150)
    int admin_user;         // INT (auth_user 테이블의 ID), NULL 가능
    char login_at[27];      // DATETIME(6) (YYYY-MM-DD HH:MM:SS.ffffff)
    char ip_address[46];    // VARCHAR(45) (IPv4/IPv6)
    int is_success;         // TINYINT(1)
} TableAdminAccessLog;

extern TableSchema admin_access_logs_schema;

// ====== 각 필드별 Setter 함수들 (타입 세이프 + 검증) ======
// 다음과 같이 사용:
//   TableAdminAccessLog cond;
//   memset(&cond, 0, sizeof(cond));
//   if (!set_admin_access_log_login_id(&cond, "admin_user")) {
//       printf("로그인 ID가 유효하지 않습니다\\n");
//   }
// 반환값: true = 검증 성공 및 저장, false = 검증 실패

static inline bool set_admin_access_log_id(TableAdminAccessLog *log, long long value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'id' is NULL.");
        return false;
    }
    log->id = value;
    return true;
}

static inline bool set_admin_access_log_login_id(TableAdminAccessLog *log, const char *value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'login_id' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for login_id is NULL.");
        return false;
    }
    if (!validate_policy_name(value)) {
        LOG_ERROR("Validation failed for login_id: Invalid value '%s'", value);
        return false;
    }
    strncpy(log->login_id, value, sizeof(log->login_id) - 1);
    log->login_id[sizeof(log->login_id) - 1] = '\0';
    return true;
}

static inline bool set_admin_access_log_admin_user(TableAdminAccessLog *log, int value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'admin_user' is NULL.");
        return false;
    }
    log->admin_user = value;
    return true;
}

static inline bool set_admin_access_log_login_at(TableAdminAccessLog *log, const char *value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'login_at' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for login_at is NULL.");
        return false;
    }
    if (!validate_datetime(value)) {
        LOG_ERROR("Validation failed for login_at: Invalid value '%s'", value);
        return false;
    }
    strncpy(log->login_at, value, sizeof(log->login_at) - 1);
    log->login_at[sizeof(log->login_at) - 1] = '\0';
    return true;
}

static inline bool set_admin_access_log_ip_address(TableAdminAccessLog *log, const char *value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'ip_address' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for ip_address is NULL.");
        return false;
    }
    if (!validate_ip_address(value)) {
        LOG_ERROR("Validation failed for ip_address: Invalid value '%s'", value);
        return false;
    }
    strncpy(log->ip_address, value, sizeof(log->ip_address) - 1);
    log->ip_address[sizeof(log->ip_address) - 1] = '\0';
    return true;
}

static inline bool set_admin_access_log_is_success(TableAdminAccessLog *log, int value) {
    if (!log) {
        LOG_ERROR("Input log structure for 'is_success' is NULL.");
        return false;
    }
    if (!validate_unsigned_byte(value)) {
        LOG_ERROR("Validation failed for is_success: Invalid value '%d'", value);
        return false;
    }
    log->is_success = value;
    return true;
}

// 간편 삽입 헬퍼
bool insert_table_admin_access_log(MYSQL *conn, const char *insert_sql, const TableAdminAccessLog *log);

int select_table_admin_access_logs( MYSQL *conn,
                                    const char *query,
                                    const TableAdminAccessLog *cond,
                                    TableAdminAccessLog **results,
                                    QueryOptions *opts,
                                    MYSQL_FIELD **fields_out,
                                    int *col_count_out );

// bool update_table_admin_access_log(MYSQL *conn,
//                                     const char *query,
//                                     const TableAdminAccessLog *data,
//                                     QueryOptions *opts);    

bool delete_table_admin_access_logs(MYSQL *conn,
                                    const char *query,
                                    const TableAdminAccessLog *cond,
                                    QueryOptions *opts);



