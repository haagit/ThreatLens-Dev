
// table_black_list_policies.c

#include <stddef.h>
#include "table_black_list_policies.h"

// === 검증 함수들 ===

// policy_id: 정확히 12자리
static bool black_list_policies_validate_policy_id(const void *value) {
    const char *id = (const char *)value;
    return id && strlen(id) == 12;
}

// policy_name: NOT NULL, 길이 <= 50
static bool black_list_policies_validate_policy_name(const void *value) {
    const char *name = (const char *)value;
    size_t len = strlen(name);
    return name && len > 0 && len <= 50;
}

// domain: NULL 가능, 길이 <= 512
static bool black_list_policies_validate_domain(const void *value) {
    const char *d = (const char *)value;
    return !d || strlen(d) <= 512;
}

// regex_pattern: NULL 가능, 길이 <= 512
static bool black_list_policies_validate_regex(const void *value) {
    const char *r = (const char *)value;
    return !r || strlen(r) <= 512;
}

// is_apply: -1, 0, 1만 허용
static bool black_list_policies_validate_is_apply(const void *value) {
    int v = *(int *)value;
    return (v == -1 || v == 0 || v == 1);
}

// is_temporary: 0 또는 1
static bool black_list_policies_validate_is_temporary(const void *value) {
    int v = *(int *)value;
    return (v == 0 || v == 1);
}

// time_zone_id: 정확히 8자리
static bool black_list_policies_validate_time_zone_id(const void *value) {
    const char *tz = (const char *)value;
    return tz && strlen(tz) == 8;
}

// danger_level: 1 또는 2
static bool black_list_policies_validate_danger_level(const void *value) {
    int v = *(int *)value;
    return (v == 1 || v == 2);
}

// category: NOT NULL, 길이 <= 50
static bool black_list_policies_validate_category(const void *value) {
    const char *c = (const char *)value;
    size_t len = strlen(c);
    return c && len > 0 && len <= 50;
}

// created_source: 1 또는 2
static bool black_list_policies_validate_created_source(const void *value) {
    int v = *(int *)value;
    return (v == 1 || v == 2);
}

// creator_id / updator_id: INT, no string validation needed

// DATETIME(6): 26~27 길이
static bool black_list_policies_validate_datetime(const void *value) {
    const char *dt = (const char *)value;
    if (!dt) return false;
    size_t len = strlen(dt);
    return (len >= 26 && len <= 27);
}

// // description: TEXT, NULL 가능
// static bool black_list_policies_validate_description(const void *value) {
//     return true; // TEXT는 길이 제한 없음
// }

// === 레코드 단위 검증 함수 ===

// domain과 regex_pattern 중 하나만 값이 있어야 함
bool validate_domain_or_regex(const TableBlackListPolicy *policy)
{
    bool has_domain = false;
    bool has_regex = false;
    if (policy->domain) {
        size_t len = strlen(policy->domain);
        has_domain = (len > 0);
    }
    if (policy->regex_pattern) {
        size_t len = strlen(policy->regex_pattern);
        has_regex = (len > 0);
    }
    return (has_domain ^ has_regex);    // XOR: 둘 중 하나만 true }
}

// === 컬럼 매핑 ===

static ColumnMapping black_list_mappings[] = {
    { "policy_id", MYSQL_TYPE_STRING, offsetof(TableBlackListPolicy, policy_id), black_list_policies_validate_policy_id, false },
    { "policy_name", MYSQL_TYPE_STRING, offsetof(TableBlackListPolicy, policy_name), black_list_policies_validate_policy_name, false },
    { "domain", MYSQL_TYPE_STRING, offsetof(TableBlackListPolicy, domain), black_list_policies_validate_domain, false },
    { "regex_pattern", MYSQL_TYPE_STRING, offsetof(TableBlackListPolicy, regex_pattern), black_list_policies_validate_regex, false },
    { "is_apply", MYSQL_TYPE_TINY, offsetof(TableBlackListPolicy, is_apply), black_list_policies_validate_is_apply, false },
    { "is_temporary", MYSQL_TYPE_TINY, offsetof(TableBlackListPolicy, is_temporary), black_list_policies_validate_is_temporary, false },
    { "expired_at", MYSQL_TYPE_STRING, offsetof(TableBlackListPolicy, expired_at), black_list_policies_validate_datetime, false },
    { "time_zone_id", MYSQL_TYPE_STRING, offsetof(TableBlackListPolicy, time_zone_id), black_list_policies_validate_time_zone_id, false },
    { "danger_level", MYSQL_TYPE_TINY, offsetof(TableBlackListPolicy, danger_level), black_list_policies_validate_danger_level, false },
    { "category", MYSQL_TYPE_STRING, offsetof(TableBlackListPolicy, category), black_list_policies_validate_category, false },
    { "created_source", MYSQL_TYPE_TINY, offsetof(TableBlackListPolicy, created_source), black_list_policies_validate_created_source, false },
    { "creator_id", MYSQL_TYPE_LONG, offsetof(TableBlackListPolicy, creator_id), NULL, false },
    { "created_at", MYSQL_TYPE_STRING, offsetof(TableBlackListPolicy, created_at), black_list_policies_validate_datetime, false },
    { "updator_id", MYSQL_TYPE_LONG, offsetof(TableBlackListPolicy, updator_id), NULL, false },
    { "updated_at", MYSQL_TYPE_STRING, offsetof(TableBlackListPolicy, updated_at), black_list_policies_validate_datetime, false },
    { "description", MYSQL_TYPE_STRING, offsetof(TableBlackListPolicy, description), validate_description, true }
};

TableSchema black_list_policies_schema = {
    "black_list_policies",
    sizeof(black_list_mappings)/sizeof(black_list_mappings[0]),
    black_list_mappings,
    sizeof(TableBlackListPolicy)
};

// bool init_struct_black_list_policies(TableBlackListPolicy *policy,
//                                      const char *policy_id,
//                                      const char *domain,
//                                      const char *time_zone_id,
//                                      int danger_level) {
//     if (!policy) {
//         LOG_ERROR("Input policy structure is NULL in init_struct_black_list_policies.");
//         return false;
//     }

//     memset(policy, 0, sizeof(TableBlackListPolicy));

//     if (!set_black_list_policy_policy_id(policy, policy_id)) {
//         LOG_ERROR("Failed to set policy_id: Invalid value '%s'", policy_id);
//         return false;
//     }

//     if (!set_black_list_policy_domain(policy, domain)) {
//         LOG_ERROR("Failed to set domain: Invalid value '%s'", domain ? domain : "(null)");
//         return false;
//     }

//     if (!set_black_list_policy_time_zone_id(policy, time_zone_id)) {
//         LOG_ERROR("Failed to set time_zone_id: Invalid value '%s'", time_zone_id ? time_zone_id : "(null)");
//         return false;
//     }

//     if (!set_black_list_policy_danger_level(policy, danger_level)) {
//         LOG_ERROR("Failed to set danger_level: Invalid value '%d'", danger_level);
//         return false;
//     }

//     return true;
// }

// 구조체 초기화 함수
void init_struct_black_list_policies(TableBlackListPolicy *policy) {
    if (!policy) return;
    memset(policy, 0, sizeof(TableBlackListPolicy));
    policy->description = NULL;  // 동적 포인터는 명시적으로 NULL
}

void clear_struct_black_list_policy(TableBlackListPolicy *policy) {

    if (!policy) return;

    // 동적 메모리 해제
    if (policy->description) {
        free(policy->description);
        policy->description = NULL;
    }

    // 나머지 필드 초기화
    memset(policy, 0, sizeof(TableBlackListPolicy));
}

// INSERT 헬퍼 함수
/**
 * @brief domain과 regex_pattern 중 하나만 값이 있어야 하는 제약조건을 검증한 후, 유효하면 insert_table_dynamic() 호출
 * 
 * @param conn MySQL 연결 객체
 * @param insert_sql INSERT 쿼리 문자열 
 * (예: "INSERT INTO black_list_policies (policy_id, policy_name, domain, regex_pattern, is_apply, is_temporary, expired_dt, time_zone_id, danger_level, category, created_source, creator_id, created_at, updator_id, updated_at, description) VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)")
 * @param policy 삽입할 TableBlackListPolicy 구조체 포인터
 * @return true 삽입 성공, false 삽입 실패 (제약조건 검증 실패 또는 DB 오류)
 */
bool insert_table_black_list_policy(MYSQL *conn, const char *insert_sql, const TableBlackListPolicy *policy)
{
    if (!validate_domain_or_regex(policy)) {
        // fprintf(stderr, "Validation failed: Either domain or regex_pattern must be set, not both.\n");
        LOG_ERROR("Validation failed: Either domain or regex_pattern must be set, not both.");
        return false;
    }
    return insert_table_dynamic(conn, insert_sql, (void *)policy, &black_list_policies_schema);
}

int select_table_black_list_policies(MYSQL *conn,
                                     const char *query,
                                     const TableBlackListPolicy *cond,
                                     TableBlackListPolicy **results,
                                     QueryOptions *opts,
                                     MYSQL_FIELD **fields_out,
                                     int *col_count_out) {
    return select_table_dynamic(conn,
                                query,
                                &black_list_policies_schema,
                                (void *)cond,
                                (void **)results,
                                opts,
                                fields_out,
                                col_count_out);
}

// int select_table_black_list_policies_domain(    MYSQL *conn,
//                                                 int is_apply,
//                                                 const char *regex_pattern,
//                                                 TableBlackListPolicy **results,
//                                                 MYSQL_FIELD **fields_out,
//                                                 int *col_count_out ) {
//     TableBlackListPolicy cond;
//     memset(&cond, 0, sizeof(cond));

//     // 조건 설정: is_apply와 regex_pattern
//     if (!set_black_list_policy_is_apply(&cond, is_apply)) {
//         LOG_ERROR("black_list_policies 구조체의 is_apply 설정 실패");
//         clear_struct_black_list_policy(&cond);
//         *results = NULL;
//         *fields_out = NULL;
//         *col_count_out = 0;
//         return -1;
//     }
//     if (!set_black_list_policy_regex_pattern(&cond, regex_pattern)) {
//         LOG_ERROR("black_list_policies 구조체의 regex_pattern 설정 실패");
//         clear_struct_black_list_policy(&cond);
//         *results = NULL;
//         *fields_out = NULL;
//         *col_count_out = 0;
//         return -1;
//     }

//     // 쿼리문 동적 구성
//     const char *select_sql = NULL;
//     if (regex_pattern == NULL) {
//         select_sql =    // 블랙리스트 정책 중 domain만 있는 정책 가져올 쿼리문
//             "SELECT policy_id, domain, time_zone_id, danger_level "
//             "FROM black_list_policies "
//             "WHERE is_apply = ? AND regex_pattern IS NULL";
//     } else {
//         select_sql =
//             "SELECT policy_id, domain, time_zone_id, danger_level "
//             "FROM black_list_policies "
//             "WHERE is_apply = ? AND regex_pattern = ?";
//     }

//     // WHERE 조건 지정
//     // QueryOptions opts = (QueryOptions){0};
//     // opts.max_rows = 10;
//     // opts.where_cols = (char *[]) { "is_apply", "regex_pattern", NULL };
//     QueryOptions opts = (QueryOptions){0};
//     opts.max_rows = 10;
//     opts.where_cols = (regex_pattern == NULL)
//         ? (char *[]) { "is_apply", "regex_pattern", NULL }
//         : (char *[]) { "is_apply", "regex_pattern", NULL };

//     // SELECT 실행
//     int fetched = select_table_black_list_policies(conn, select_sql,
//                                                    &cond, results, &opts,
//                                                    fields_out, col_count_out);

//     if (fetched >= 0) {
//         LOG_INFO("black_list_policies 테이블 SELECT 성공: %d건 조회됨", fetched);

//         // 결과물 로그 출력 (예시)
//         for (int i = 0; i < fetched; i++) {
//             TableBlackListPolicy *row = &(*results)[i];
//             LOG_INFO("Row %d: policy_id=%s, domain=%s, time_zone_id=%s, danger_level=%d",
//                      i,
//                      row->policy_id,
//                      row->domain,
//                      row->time_zone_id,
//                      row->danger_level);
//         }
//     } else {
//         LOG_ERROR("black_list_policies 테이블 SELECT 쿼리 실행 실패");
//         *results = NULL;
//         *fields_out = NULL;
//         *col_count_out = 0;
//     }

//     clear_struct_black_list_policy(&cond);
//     return fetched;
// }

// 블랙 리스트 정규표현식만 있는 정책 가져올 쿼리문
// SELECT policy_id, regex_pattern, time_zone_id, danger_level FROM black_list_policies WHERE is_apply = 1 and domain is null;
// int select_table_black_list_policies_regex_pattern( MYSQL *conn,
//                                                     int is_apply,
//                                                     const char *domain,
//                                                     TableBlackListPolicy **results,
//                                                     MYSQL_FIELD **fields_out,
//                                                     int *col_count_out) {
//     TableBlackListPolicy cond;
//     memset(&cond, 0, sizeof(cond));

//     // 조건 설정: is_apply와 regex_pattern
//     if (!set_black_list_policy_is_apply(&cond, is_apply)) {
//         LOG_ERROR("black_list_policies 구조체의 is_apply 설정 실패");
//         clear_struct_black_list_policy(&cond);
//         *results = NULL;
//         *fields_out = NULL;
//         *col_count_out = 0;
//         return -1;
//     }
//     if (!set_black_list_policy_domain(&cond, domain)) {
//         LOG_ERROR("black_list_policies 구조체의 domain 설정 실패");
//         clear_struct_black_list_policy(&cond);
//         *results = NULL;
//         *fields_out = NULL;
//         *col_count_out = 0;
//         return -1;
//     }

//     // 쿼리문 동적 구성
//     const char *select_sql = NULL;
//     if (domain == NULL) {   // select * from black_list_policies WHERE is_apply = 1 AND domain IS NULL;
//         select_sql =    // 블랙리스트 정책 중 domain만 있는 정책 가져올 쿼리문
//             "SELECT policy_id, regex_pattern, time_zone_id, danger_level "
//             "FROM black_list_policies "
//             "WHERE is_apply = ? AND domain IS NULL";
//         LOG_DEBUG( "null 쿼리 : %s\n", select_sql );

//     } else {
//         select_sql =
//             "SELECT policy_id, regex_pattern, time_zone_id, danger_level "
//             "FROM black_list_policies "
//             "WHERE is_apply = ? AND domain = ?";
//         LOG_DEBUG( "? 쿼리 : %s\n", select_sql );
//     }

//     // WHERE 조건 지정
//     // QueryOptions opts = (QueryOptions){0};
//     // opts.max_rows = 10;
//     // opts.where_cols = (char *[]) { "is_apply", "regex_pattern", NULL };
//     QueryOptions opts = (QueryOptions){0};
//     opts.max_rows = 10;
//     opts.where_cols = (domain == NULL)
//         ? (char *[]) { "is_apply", "domain", NULL }
//         : (char *[]) { "is_apply", "domain", NULL };

//     // SELECT 실행
//     int fetched = select_table_black_list_policies(conn, select_sql,
//                                                    &cond, results, &opts,
//                                                    fields_out, col_count_out);

//     if (fetched >= 0)
//     {
//         LOG_INFO("black_list_policies 테이블 SELECT 성공: %d건 조회됨", fetched);

//         // 결과물 로그 출력 (예시)
//         // for (int i = 0; i < fetched; i++) {
//         //     TableBlackListPolicy *row = &(*results)[i];
//         //     LOG_INFO("Row %d: policy_id=%s, domain=%s, time_zone_id=%s, danger_level=%d",
//         //              i,
//         //              row->policy_id,
//         //              row->domain,
//         //              row->time_zone_id,
//         //              row->danger_level);
//         // }
//     }
//     else
//     {
//         LOG_ERROR("black_list_policies 테이블 SELECT 쿼리 실행 실패");
//         *results = NULL;
//         *fields_out = NULL;
//         *col_count_out = 0;
//     }

//     clear_struct_black_list_policy(&cond);
//     return fetched;
// }

// 테스트 용 ?
// int select_table_black_list_policies_regex_pattern(MYSQL *conn,
//                                                   int is_apply,
//                                                   const char *pattern,
//                                                   TableBlackListPolicy **results_out,
//                                                   MYSQL_FIELD **fields_out,
//                                                   int *col_count_out) {
//     MYSQL_RES *res;
//     MYSQL_ROW row;
//     int fetched = 0;

//     // 쿼리 실행
//     char query[512];
//     snprintf(query, sizeof(query),
//              "SELECT policy_id, regex_pattern, time_zone_id, danger_level "
//              "FROM black_list_policies "
//              "WHERE is_apply = %d AND domain IS NULL",
//              is_apply);

//     if (mysql_query(conn, query)) {
//         fprintf(stderr, "Query failed: %s\n", mysql_error(conn));
//         return -1;
//     }

//     // 전체 결과를 메모리에 올림
//     res = mysql_store_result(conn);
//     if (!res) {
//         fprintf(stderr, "mysql_store_result() failed: %s\n", mysql_error(conn));
//         return -1;
//     }

//     int num_rows = mysql_num_rows(res);
//     int num_fields = mysql_num_fields(res);

//     *col_count_out = num_fields;
//     *fields_out = mysql_fetch_fields(res);

//     // 결과 배열 할당
//     *results_out = malloc(num_rows * sizeof(TableBlackListPolicy));
//     if (!*results_out) {
//         fprintf(stderr, "malloc failed\n");
//         mysql_free_result(res);
//         return -1;
//     }

//     // 결과 fetch
//     int i = 0;
//     while ((row = mysql_fetch_row(res))) {
//         TableBlackListPolicy *r = &(*results_out)[i];

//         if (row[0]) strncpy(r->policy_id, row[0], sizeof(r->policy_id)-1);
//         else r->policy_id[0] = '\0';

//         if (row[1]) strncpy(r->regex_pattern, row[1], sizeof(r->regex_pattern)-1);
//         else r->regex_pattern[0] = '\0';

//         if (row[2]) strncpy(r->time_zone_id, row[2], sizeof(r->time_zone_id)-1);
//         else r->time_zone_id[0] = '\0';

//         r->danger_level = row[3] ? atoi(row[3]) : 0;


//         i++;
//     }

//     fetched = i;

//     mysql_free_result(res);
//     return fetched;
// }

bool delete_table_black_list_policies(MYSQL *conn,
                                     const char *query,
                                     const TableBlackListPolicy *cond,
                                     QueryOptions *opts) {
    return delete_table_dynamic(conn, query, (void *)cond, &black_list_policies_schema,
                                opts);
}

// void free_black_list_policy_results(TableBlackListPolicy *results, int count) {
//     if (!results) return;

//     for (int i = 0; i < count; i++) {
//         if (results[i].description) {
//             free(results[i].description);
//             results[i].description = NULL;
//         }
//     }
//     free(results);
// }

void print_and_free_black_list_policy_results(TableBlackListPolicy *results,
                                              MYSQL_FIELD *fields,
                                              int col_count,
                                              int fetched) {
    if (!results || fetched <= 0) return;

    for (int i = 0; i < fetched; i++) {
        printf("Row %d:\n", i);

        for (int j = 0; j < col_count; j++) {
            const char *colname = fields[j].name;
            enum enum_field_types type = fields[j].type;

            // 문자열 계열
            if (type == MYSQL_TYPE_STRING || type == MYSQL_TYPE_VAR_STRING ||
                type == MYSQL_TYPE_VARCHAR || type == MYSQL_TYPE_DATE ||
                type == MYSQL_TYPE_DATETIME || type == MYSQL_TYPE_TIME ||
                type == MYSQL_TYPE_TIMESTAMP) {

                const char *val = NULL;

                if (strcmp(colname, "policy_id") == 0) val = results[i].policy_id;
                else if (strcmp(colname, "policy_name") == 0) val = results[i].policy_name;
                else if (strcmp(colname, "domain") == 0) val = results[i].domain;
                else if (strcmp(colname, "regex_pattern") == 0) val = results[i].regex_pattern;
                else if (strcmp(colname, "expired_at") == 0) val = results[i].expired_at;
                else if (strcmp(colname, "time_zone_id") == 0) val = results[i].time_zone_id;
                else if (strcmp(colname, "category") == 0) val = results[i].category;
                else if (strcmp(colname, "created_at") == 0) val = results[i].created_at;
                else if (strcmp(colname, "updated_at") == 0) val = results[i].updated_at;
                else if (strcmp(colname, "description") == 0) val = results[i].description;

                printf("  %s = %s\n", colname, val ? val : "(NULL)");
            }

            // 숫자 계열
            else if (type == MYSQL_TYPE_TINY || type == MYSQL_TYPE_SHORT ||
                     type == MYSQL_TYPE_LONG || type == MYSQL_TYPE_INT24 ||
                     type == MYSQL_TYPE_LONGLONG) {

                int val = 0;

                if (strcmp(colname, "is_apply") == 0) val = results[i].is_apply;
                else if (strcmp(colname, "is_temporary") == 0) val = results[i].is_temporary;
                else if (strcmp(colname, "danger_level") == 0) val = results[i].danger_level;
                else if (strcmp(colname, "created_source") == 0) val = results[i].created_source;
                else if (strcmp(colname, "creator_id") == 0) val = results[i].creator_id;
                else if (strcmp(colname, "updator_id") == 0) val = results[i].updator_id;

                printf("  %s = %d\n", colname, val);
            }

            // 기타 타입
            else {
                printf("  %s = (unsupported type)\n", colname);
            }
        }

        // description 해제
        if (results[i].description) {
            free(results[i].description);
            results[i].description = NULL;
        }
    }

    free(results);
}
