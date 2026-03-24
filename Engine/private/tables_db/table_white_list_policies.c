
#include <stddef.h>
#include "table_white_list_policies.h"

// policy_id: 길이가 정확히 12여야 함
bool white_list_policies_validate_policy_id(const void *value) {
    const char *id = (const char *)value;
    return id != NULL && strlen(id) == 12;
}

// policy_name: NULL 불가, 길이 1~50
bool white_list_policies_validate_policy_name(const void *value) {
    const char *name = (const char *)value;
    size_t len = strlen(name);
    return name != NULL && len > 0 && len <= 50;
}

// domain: NULL 불가, 길이 1~512
bool white_list_policies_validate_domain(const void *value) {
    const char *domain = (const char *)value;
    size_t len = strlen(domain);
    return domain != NULL && len > 0 && len <= 512;
}

// is_apply: 0, 1, -1만 허용
bool white_list_policies_validate_is_apply(const void *value) {
    int v = *(const int *)value;
    return (v == 0 || v == 1 || v == -1);
}

// creator_id/updator_id: now INT (auth_user ID), no string validation needed

// created_at/updated_at: DATETIME(6) 26..27 chars
static bool white_list_policies_validate_datetime(const void *value) {
    const char *dt = (const char *)value;
    if (!dt) return false;
    size_t len = strlen(dt);
    return (len >= 26 && len <= 27);
}

// // description: NULL 허용, 길이 제한 없음
// bool white_list_policies_validate_description(const void *value) {
//     // return true; // 자유 입력 가능
//     const char *str = (const char *)value;
//     return strlen(str) < 1024; // Allow empty but limit to 1024 chars
// }

ColumnMapping white_list_policies_columns[] = {
    { "policy_id", MYSQL_TYPE_STRING, offsetof(TableWhiteListPolicy, policy_id), white_list_policies_validate_policy_id, false },
    { "policy_name", MYSQL_TYPE_STRING, offsetof(TableWhiteListPolicy, policy_name), white_list_policies_validate_policy_name, false },
    { "domain", MYSQL_TYPE_STRING, offsetof(TableWhiteListPolicy, domain), white_list_policies_validate_domain, false },
    { "is_apply", MYSQL_TYPE_TINY, offsetof(TableWhiteListPolicy, is_apply), white_list_policies_validate_is_apply, false },
    { "creator_id", MYSQL_TYPE_LONG, offsetof(TableWhiteListPolicy, creator_id), NULL, false },
    { "created_at", MYSQL_TYPE_STRING, offsetof(TableWhiteListPolicy, created_at), white_list_policies_validate_datetime, false },
    { "updator_id", MYSQL_TYPE_LONG, offsetof(TableWhiteListPolicy, updator_id), NULL, false },
    { "updated_at", MYSQL_TYPE_STRING, offsetof(TableWhiteListPolicy, updated_at), white_list_policies_validate_datetime, false },
    { "description", MYSQL_TYPE_STRING, offsetof(TableWhiteListPolicy, description), validate_description, true }
};

TableSchema white_list_policies_schema = {
    "white_list_policies",
    sizeof(white_list_policies_columns)/sizeof(white_list_policies_columns[0]),
    white_list_policies_columns,
    sizeof(TableWhiteListPolicy)
};

void clear_struct_white_list_policies(TableWhiteListPolicy *policy)
{
    if (!policy) return;

    if (policy->description) {
        free(policy->description);
        policy->description = NULL;
    }

    // 다른 필드들은 char 배열로 선언되어 있어서 free 불필요
    // (policy_id, policy_name, domain, created_at, updated_at 등)

    // 구조체 전체 초기화
    memset(policy, 0, sizeof(TableWhiteListPolicy));
}

// 편의용 insert helper
bool insert_table_white_list_policy(MYSQL *conn, const char *insert_sql, const TableWhiteListPolicy *policy) {
    return insert_table_dynamic(conn, insert_sql, (void *)policy, &white_list_policies_schema);
}

/**
 * &white_list_policies_schema: WhiteListPolicy 테이블의 스키마 정의
 * (void *)cond: 조건 구조체를 범용 포인터로 변환
 * (void **)&results: 결과 구조체 배열을 범용 포인터로 변환
 * 결국 select_table_dynamic이 모든 테이블에 대해 공통적으로 동작할 수 있게 하고,
 * 이  함수는 WhiteListPolicy 전용으로 타입을 맞춰주는 역할을 합니다.
 */
int select_table_white_list_policies(MYSQL *conn,
                                     const char *query,
                                     const TableWhiteListPolicy *cond,
                                     TableWhiteListPolicy **results,
                                     QueryOptions *opts,
                                     MYSQL_FIELD **fields_out,
                                     int *col_count_out) {
    return select_table_dynamic(conn,
                                query,
                                &white_list_policies_schema,
                                (void *)cond,
                                (void **)results,
                                opts,
                                fields_out,
                                col_count_out);
}

bool update_table_white_list_policies(MYSQL *conn,
                                      const char *query,
                                      const TableWhiteListPolicy *data,
                                      QueryOptions *opts) {
    return update_table_dynamic(conn, query, (void *)data, &white_list_policies_schema,
                                opts);
}

bool delete_table_white_list_policies(MYSQL *conn,
                                      const char *query,
                                      const TableWhiteListPolicy *cond,
                                      QueryOptions *opts) {
    return delete_table_dynamic(conn, query, (void *)cond, &white_list_policies_schema,
                                opts);
}
