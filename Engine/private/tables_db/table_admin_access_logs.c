
// table_admin_access_logs.c

#include "table_admin_access_logs.h"

// === 검증 함수들 ===

// login_id: NOT NULL, 길이 <= 150 (VARCHAR(150))
static bool admin_access_logs_validate_login_id(const void *value) {
    const char *id = (const char *)value;
    if (!id) return false;
    size_t len = strlen(id);
    return len > 0 && len <= 150;
}

// admin_user: INT (auth_user id), NULL 가능 – no string validation

// login_at: DATETIME(6) 문자열 길이 26~27
static bool admin_access_logs_validate_datetime(const void *value) {
    const char *dt = (const char *)value;
    if (!dt) return false;
    size_t len = strlen(dt);
    return (len >= 26 && len <= 27);
}

// ip_address: NOT NULL, 길이 <= 45
static bool admin_access_logs_validate_ip(const void *value) {
    const char *ip = (const char *)value;
    size_t len = strlen(ip);
    return ip && len > 0 && len <= 45;
}

// is_success: 0 또는 1
static bool admin_access_logs_validate_is_success(const void *value) {
    int v = *(int *)value;
    return (v == 0 || v == 1);
}

// === 컬럼 매핑 ===
static ColumnMapping admin_access_mappings[] = {
    { "id", MYSQL_TYPE_LONGLONG, offsetof(TableAdminAccessLog, id), NULL, false },
    { "login_id", MYSQL_TYPE_STRING, offsetof(TableAdminAccessLog, login_id), admin_access_logs_validate_login_id, false },
    { "admin_user", MYSQL_TYPE_LONG, offsetof(TableAdminAccessLog, admin_user), NULL, false },
    { "login_at", MYSQL_TYPE_STRING, offsetof(TableAdminAccessLog, login_at), admin_access_logs_validate_datetime, false },
    { "ip_address", MYSQL_TYPE_STRING, offsetof(TableAdminAccessLog, ip_address), admin_access_logs_validate_ip, false },
    { "is_success", MYSQL_TYPE_TINY, offsetof(TableAdminAccessLog, is_success), admin_access_logs_validate_is_success, false }
};

TableSchema admin_access_logs_schema = {
    "admin_access_logs",
    sizeof(admin_access_mappings)/sizeof(admin_access_mappings[0]),
    admin_access_mappings,
    sizeof(TableAdminAccessLog)
};


bool insert_table_admin_access_log(MYSQL *conn, const char *insert_sql, const TableAdminAccessLog *log) {
    return insert_table_dynamic(conn, insert_sql, (void *)log, &admin_access_logs_schema);
}

int select_table_admin_access_logs(MYSQL *conn,
                                     const char *query,
                                     const TableAdminAccessLog *cond,
                                     TableAdminAccessLog **results,
                                     QueryOptions *opts,
                                     MYSQL_FIELD **fields_out,
                                     int *col_count_out) {
    return select_table_dynamic(conn,
                                query,
                                &admin_access_logs_schema,
                                (void *)cond,
                                (void **)results,
                                opts,
                                fields_out,
                                col_count_out);
}

bool delete_table_admin_access_logs(MYSQL *conn,
                                    const char *query,
                                    const TableAdminAccessLog *cond,
                                   QueryOptions *opts) {
    return delete_table_dynamic(conn, query, (void *)cond, &admin_access_logs_schema,
                                opts);
}
