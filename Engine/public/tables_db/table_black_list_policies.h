
// table_black_list_policies.h

#pragma once

// #ifndef TABLE_BLACK_LIST_POLICIES_H
// #define TABLE_BLACK_LIST_POLICIES_H

#include "db_function.h" // ColumnMapping, TableSchema 타입 사용
#include "column_validation.h"

typedef struct {
    char policy_id[13];        // CHAR(12)
    char policy_name[51];      // VARCHAR(50)
    char domain[513];          // VARCHAR(512) NULL
    char regex_pattern[513];   // VARCHAR(512) NULL
    int is_apply;              // TINYINT(1)
    int is_temporary;          // TINYINT(1)
    char expired_at[27];       // DATETIME(6) (NULL 가능)
    char time_zone_id[9];      // CHAR(8) (NULL 가능)
    int danger_level;          // TINYINT
    char category[51];         // VARCHAR(50)
    int created_source;        // TINYINT
    int creator_id;            // INT (auth_user id)
    char created_at[27];       // DATETIME(6)
    int updator_id;            // INT (auth_user id)
    char updated_at[27];       // DATETIME(6)
    // char description[2048];    // TEXT
    char *description;   // TEXT → 동적 할당
} TableBlackListPolicy;

extern TableSchema black_list_policies_schema;

// 레코드 단위 검증 함수 (domain/regex 제약조건)
// bool validate_domain_or_regex(const TableBlackListPolicy *policy);

void clear_struct_black_list_policy(TableBlackListPolicy *policy);

// ====== 각 필드별 Setter 함수들 (타입 세이프 + 검증) ======
//   TableBlackListPolicy policy;
//   memset(&policy, 0, sizeof(policy));
//   if (!set_black_list_policy_policy_id(&policy, "p00000000001")) { return; }
// 반환값: true = 검증 성공 및 저장, false = 검증 실패
static inline bool set_black_list_policy_policy_id(TableBlackListPolicy *policy, const char *value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'policy_id' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for policy_id is NULL.");
        return false;
    }
    if (!validate_policy_id(value)) {
        LOG_ERROR("Validation failed for policy_id: Invalid value '%s'", value);
        return false;
    }
    strncpy(policy->policy_id, value, sizeof(policy->policy_id) - 1);
    policy->policy_id[sizeof(policy->policy_id) - 1] = '\0';
    return true;
}

static inline bool set_black_list_policy_policy_name(TableBlackListPolicy *policy, const char *value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'policy_name' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for policy_name is NULL.");
        return false;
    }
    if (!validate_policy_name(value)) {
        LOG_ERROR("Validation failed for policy_name: Invalid value '%s'", value);
        return false;
    }
    strncpy(policy->policy_name, value, sizeof(policy->policy_name) - 1);
    policy->policy_name[sizeof(policy->policy_name) - 1] = '\0';
    return true;
}

static inline bool set_black_list_policy_domain(TableBlackListPolicy *policy, const char *value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'domain' is NULL.");
        return false;
    }
    if (value && !validate_domain(value)) {
        LOG_ERROR("Validation failed for domain: Invalid value '%s'", value);
        return false;
    }
    if (value) {
        strncpy(policy->domain, value, sizeof(policy->domain) - 1);
        policy->domain[sizeof(policy->domain) - 1] = '\0';
    } else {
        policy->domain[0] = '\0';
    }
    return true;
}

static inline bool set_black_list_policy_regex_pattern(TableBlackListPolicy *policy, const char *value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'regex_pattern' is NULL.");
        return false;
    }
    if (value) {
        strncpy(policy->regex_pattern, value, sizeof(policy->regex_pattern) - 1);
        policy->regex_pattern[sizeof(policy->regex_pattern) - 1] = '\0';
    } else {
        policy->regex_pattern[0] = '\0';
    }
    return true;
}

static inline bool set_black_list_policy_is_apply(TableBlackListPolicy *policy, int value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'is_apply' is NULL.");
        return false;
    }
    if (!validate_unsigned_byte(value)) {
        LOG_ERROR("Validation failed for is_apply: Invalid value '%d'", value);
        return false;
    }
    policy->is_apply = value;
    return true;
}

static inline bool set_black_list_policy_is_temporary(TableBlackListPolicy *policy, int value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'is_temporary' is NULL.");
        return false;
    }
    if (!validate_unsigned_byte(value)) {
        LOG_ERROR("Validation failed for is_temporary: Invalid value '%d'", value);
        return false;
    }
    policy->is_temporary = value;
    return true;
}

static inline bool set_black_list_policy_expired_at(TableBlackListPolicy *policy, const char *value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'expired_at' is NULL.");
        return false;
    }
    // NULL 허용
    if (value == NULL) {
        return true;
    }

    if (value && !validate_datetime(value)) {
        LOG_ERROR("Validation failed for expired_at: Invalid value '%s'", value);
        return false;
    }
    if (value) {
        strncpy(policy->expired_at, value, sizeof(policy->expired_at) - 1);
        policy->expired_at[sizeof(policy->expired_at) - 1] = '\0';
    } else {
        policy->expired_at[0] = '\0';
    }
    return true;
}

static inline bool set_black_list_policy_time_zone_id(TableBlackListPolicy *policy, const char *value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'time_zone_id' is NULL.");
        return false;
    }

    // NULL 허용
    if (value == NULL) {
        return true;
    }

    if (value && !validate_policy_id(value)) {
        LOG_ERROR("Validation failed for time_zone_id: Invalid value '%s'", value);
        return false;
    }
    if (value) {
        strncpy(policy->time_zone_id, value, sizeof(policy->time_zone_id) - 1);
        policy->time_zone_id[sizeof(policy->time_zone_id) - 1] = '\0';
    } else {
        policy->time_zone_id[0] = '\0';
    }
    return true;
}

static inline bool set_black_list_policy_danger_level(TableBlackListPolicy *policy, int value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'danger_level' is NULL.");
        return false;
    }
    if (!validate_unsigned_byte(value)) {
        LOG_ERROR("Validation failed for danger_level: Invalid value '%d'", value);
        return false;
    }
    policy->danger_level = value;
    return true;
}

static inline bool set_black_list_policy_category(TableBlackListPolicy *policy, const char *value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'category' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for category is NULL.");
        return false;
    }
    if (!validate_policy_name(value)) {
        LOG_ERROR("Validation failed for category: Invalid value '%s'", value);
        return false;
    }
    strncpy(policy->category, value, sizeof(policy->category) - 1);
    policy->category[sizeof(policy->category) - 1] = '\0';
    return true;
}

static inline bool set_black_list_policy_created_source(TableBlackListPolicy *policy, int value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'created_source' is NULL.");
        return false;
    }
    if (!validate_unsigned_byte(value)) {
        LOG_ERROR("Validation failed for created_source: Invalid value '%d'", value);
        return false;
    }
    policy->created_source = value;
    return true;
}

static inline bool set_black_list_policy_creator_id(TableBlackListPolicy *policy, int value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'creator_id' is NULL.");
        return false;
    }
    policy->creator_id = value;
    return true;
}

static inline bool set_black_list_policy_created_at(TableBlackListPolicy *policy, const char *value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'created_at' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for created_at is NULL.");
        return false;
    }
    if (!validate_datetime(value)) {
        LOG_ERROR("Validation failed for created_at: Invalid value '%s'", value);
        return false;
    }
    strncpy(policy->created_at, value, sizeof(policy->created_at) - 1);
    policy->created_at[sizeof(policy->created_at) - 1] = '\0';
    return true;
}

static inline bool set_black_list_policy_updator_id(TableBlackListPolicy *policy, int value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'updator_id' is NULL.");
        return false;
    }
    policy->updator_id = value;
    return true;
}

static inline bool set_black_list_policy_updated_at(TableBlackListPolicy *policy, const char *value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'updated_at' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for updated_at is NULL.");
        return false;
    }
    if (!validate_datetime(value)) {
        LOG_ERROR("Validation failed for updated_at: Invalid value '%s'", value);
        return false;
    }
    strncpy(policy->updated_at, value, sizeof(policy->updated_at) - 1);
    policy->updated_at[sizeof(policy->updated_at) - 1] = '\0';
    return true;
}

// static inline bool set_black_list_policy_description(TableBlackListPolicy *policy, const char *value) {
//     if (!policy) {
//         LOG_ERROR("Input policy structure for 'description' is NULL.");
//         return false;
//     }
//     if (value && !validate_description(value)) {
//         LOG_ERROR("Validation failed for description: Invalid value '%s'", value);
//         return false;
//     }
//     char *new_desc = value ? strdup(value) : NULL;
//     if (value && !new_desc) {
//         LOG_ERROR("Memory allocation failed for description.");
//         return false;
//     }
//     if (policy->description) free(policy->description);
//     policy->description = new_desc;
//     return true;
// }
static inline bool set_black_list_policy_description(TableBlackListPolicy *policy, const char *value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'description' is NULL.");
        return false;
    }
    if (value && !validate_description(value)) {
        LOG_ERROR("Validation failed for description: Invalid value '%s'", value);
        return false;
    }
    if (policy->description) free(policy->description);
    policy->description = value ? strdup(value) : NULL;
    if (value && !policy->description) {
        LOG_ERROR("Memory allocation failed for description.");
        return false;
    }
    return true;
}

// INSERT 헬퍼 함수 (쿼리문 매개변수)
bool insert_table_black_list_policy(MYSQL *conn, const char *insert_sql, const TableBlackListPolicy *policy);

int select_table_black_list_policies(   MYSQL *conn,
                                        const char *query,
                                        const TableBlackListPolicy *cond,
                                        TableBlackListPolicy **results,
                                        QueryOptions *opts,
                                        MYSQL_FIELD **fields_out,
                                        int *col_count_out );

// int select_table_black_list_policies_domain(    MYSQL *conn,
//                                                 int is_apply,
//                                                 const char *regex_pattern,
//                                                 TableBlackListPolicy **results,
//                                                 MYSQL_FIELD **fields_out,
//                                                 int *col_count_out);

// int select_table_black_list_policies_regex_pattern( MYSQL *conn,
//                                                     int is_apply,
//                                                     const char *regex_pattern,
//                                                     TableBlackListPolicy **results,
//                                                     MYSQL_FIELD **fields_out,
//                                                     int *col_count_out);

bool delete_table_black_list_policies(MYSQL *conn,
                                      const char *query,
                                      const TableBlackListPolicy *cond,
                                      QueryOptions *opts);

// void free_black_list_policy_results(TableBlackListPolicy *results, int count);
void print_and_free_black_list_policy_results(TableBlackListPolicy *results,
                                              MYSQL_FIELD *fields,
                                              int col_count,
                                              int fetched);