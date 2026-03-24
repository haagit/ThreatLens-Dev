
// table_access_time_policies.c

#include "table_access_time_policies.h"

// === 검증 함수들 ===

// time_zone_id: 정확히 8자리
static bool access_time_policies_validate_time_zone_id(const void *value) {
    const char *id = (const char *)value;
    return id && strlen(id) == 8;
}

// time_zone_name: NOT NULL, 길이 <= 100
static bool access_time_policies_validate_time_zone_name(const void *value) {
    const char *name = (const char *)value;
    size_t len = strlen(name);
    return name && len > 0 && len <= 100;
}

// utc: -12 ~ +14 범위 (일반적인 UTC 오프셋)
static bool access_time_policies_validate_utc(const void *value) {
    int v = *(int *)value;
    return (v >= -12 && v <= 14);
}

// TIME: 문자열 길이 8 ("HH:MM:SS")
static bool access_time_policies_validate_time(const void *value) {
    const char *t = (const char *)value;
    return t && strlen(t) == 8;
}

// days_of_week: 0 ~ 127 (비트마스크)
static bool access_time_policies_validate_days_of_week(const void *value) {
    int v = *(int *)value;
    return (v >= 0 && v <= 127);
}

// creator_id / updator_id: now stored as INT (auth_user id)
// no string validation necessary – just accept any int

// DATETIME(6): 문자열 길이 26~27 (유동적 밀리초 포함)
static bool access_time_policies_validate_datetime(const void *value) {
    const char *dt = (const char *)value;
    if (!dt) return false;
    size_t len = strlen(dt);
    return (len >= 26 && len <= 27);
}

// // description: TEXT, NULL 가능
// static bool access_time_policies_validate_description(const void *value) {
// //  return true;
//     return validate_description(value);
// }

// === 컬럼 매핑 ===
static ColumnMapping access_time_mappings[] = {
    { "time_zone_id", MYSQL_TYPE_STRING, offsetof(TableAccessTimePolicy, time_zone_id), access_time_policies_validate_time_zone_id, false },
    { "time_zone_name", MYSQL_TYPE_STRING, offsetof(TableAccessTimePolicy, time_zone_name), access_time_policies_validate_time_zone_name, false },
    { "utc", MYSQL_TYPE_TINY, offsetof(TableAccessTimePolicy, utc), access_time_policies_validate_utc, false },
    { "start_time", MYSQL_TYPE_STRING, offsetof(TableAccessTimePolicy, start_time), access_time_policies_validate_time, false },
    { "end_time", MYSQL_TYPE_STRING, offsetof(TableAccessTimePolicy, end_time), access_time_policies_validate_time, false },
    { "days_of_week", MYSQL_TYPE_TINY, offsetof(TableAccessTimePolicy, days_of_week), access_time_policies_validate_days_of_week, false },
    { "creator_id", MYSQL_TYPE_LONG, offsetof(TableAccessTimePolicy, creator_id), NULL, false },
    { "created_at", MYSQL_TYPE_STRING, offsetof(TableAccessTimePolicy, created_at), access_time_policies_validate_datetime, false },
    { "updator_id", MYSQL_TYPE_LONG, offsetof(TableAccessTimePolicy, updator_id), NULL, false },
    { "updated_at", MYSQL_TYPE_STRING, offsetof(TableAccessTimePolicy, updated_at), access_time_policies_validate_datetime, false },
    { "description", MYSQL_TYPE_STRING, offsetof(TableAccessTimePolicy, description), NULL, true }
};

TableSchema access_time_policies_schema = {
    "access_time_policies",
    sizeof(access_time_mappings)/sizeof(access_time_mappings[0]),
    access_time_mappings,
    sizeof(TableAccessTimePolicy)
};

// 테스트 용 쿼리
// INSERT INTO access_time_policies (
//     time_zone_id,
//     time_zone_name,
//     utc,
//     start_time,
//     end_time,
//     days_of_week,
//     creator_id,
//     created_at,
//     updator_id,
//     updated_at,
//     description
// )
// VALUES
// -- 연속 구간
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'Asia/Seoul', 9, '09:00:00', '18:00:00', 14, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '월~수 근무'),   -- 2+4+8=14
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'Asia/Tokyo', 9, '08:00:00', '17:00:00', 56, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '수~금 근무'),   -- 8+16+32=56
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'Asia/Shanghai', 8, '09:00:00', '18:00:00', 96, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '금~토 근무'), -- 32+64=96
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'Asia/Hong_Kong', 8, '09:30:00', '18:30:00', 65, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '토~일 근무'), -- 64+1=65
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'Asia/Singapore', 8, '08:30:00', '17:30:00', 62, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '월~금 근무'), -- 2+4+8+16+32=62
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'Asia/Kuala_Lumpur', 8, '09:00:00', '18:00:00', 7, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '일~화 근무'), -- 1+2+4=7
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'Asia/Bangkok', 7, '08:00:00', '17:00:00', 28, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '화~목 근무'),   -- 4+8+16=28
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'Asia/Jakarta', 7, '09:00:00', '18:00:00', 120, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '목~토 근무'),  -- 16+32+64=120
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'Asia/Manila', 8, '08:00:00', '17:00:00', 3, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '일~월 근무'),     -- 1+2=3
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'Asia/Delhi', 6, '09:30:00', '18:30:00', 24, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '화~목 근무'),     -- 4+8+12=24

// -- 특정 요일만
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'Europe/London', 0, '09:00:00', '17:00:00', 2, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '월요일만 근무'),
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'Europe/Paris', 1, '09:00:00', '18:00:00', 4, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '화요일만 근무'),
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'Europe/Berlin', 1, '08:00:00', '17:00:00', 8, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '수요일만 근무'),
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'Europe/Moscow', 3, '09:00:00', '18:00:00', 16, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '목요일만 근무'),
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'America/New_York', -5, '09:00:00', '17:00:00', 32, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '금요일만 근무'),
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'America/Chicago', -6, '08:00:00', '16:00:00', 64, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '토요일만 근무'),
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'America/Denver', -7, '09:00:00', '17:00:00', 1, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '일요일만 근무'),
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'America/Los_Angeles', -8, '09:00:00', '17:00:00', 34, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '월+금 근무'),
// (CONCAT('T', LPAD(nextval(seq_timezone_id), 7, '0')), 'Australia/Sydney', 10, '08:30:00', '17:30:00', 127, 1, CURRENT_TIMESTAMP, 1, CURRENT_TIMESTAMP, '매일 근무');

bool insert_table_access_time_policy(MYSQL *conn, const char *insert_sql, const TableAccessTimePolicy *policy) {
    return insert_table_dynamic(conn, insert_sql, (void *)policy, &access_time_policies_schema);
}

int select_table_access_time_policies(MYSQL *conn,
                                     const char *query,
                                     const TableAccessTimePolicy *cond,
                                     TableAccessTimePolicy **results,
                                     QueryOptions *opts,
                                     MYSQL_FIELD **fields_out,
                                     int *col_count_out) {
    return select_table_dynamic(conn,
                                query,
                                &access_time_policies_schema,
                                (void *)cond,
                                (void **)results,
                                opts,
                                fields_out,
                                col_count_out);
}

bool update_table_access_time_policies(MYSQL *conn,
                                       const char *query,
                                       const TableAccessTimePolicy *data,
                                       QueryOptions *opts) {
    return update_table_dynamic(conn, query, (void *)data, &access_time_policies_schema,
                                opts);
}

bool delete_table_access_time_policies(MYSQL *conn,
                                       const char *query,
                                       const TableAccessTimePolicy *cond,
                                       QueryOptions *opts) {
    return delete_table_dynamic(conn, query, (void *)cond, &access_time_policies_schema,
                                opts);
}

