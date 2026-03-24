
#pragma once

// #ifndef WHITE_LIST_POLICIES_H
// #define WHITE_LIST_POLICIES_H

#include "db_function.h" // ColumnMapping, TableSchema 타입 사용
#include "column_validation.h"

// 테이블( 레코드 ) 구조체 정의
typedef struct {
    char policy_id[13];           // CHAR(12)
    char policy_name[51];         // VARCHAR(50)
    char domain[513];             // VARCHAR(512)
    int is_apply;                 // TINYINT
    int creator_id;               // INT (auth_user id)
    char created_at[27];          // DATETIME(6)
    int updator_id;               // INT (auth_user id)
    char updated_at[27];          // DATETIME(6)
    // char description[2048];       // TEXT NULL
    char *description;   // TEXT → 동적 할당
} TableWhiteListPolicy;

// 스키마 선언
extern TableSchema white_list_policies_schema;

void clear_struct_white_list_policies(TableWhiteListPolicy *policy);

// ====== 각 필드별 Setter 함수들 (타입 세이프 + 검증) ======
//   TableWhiteListPolicy policy;
//   memset(&policy, 0, sizeof(policy));
//   if (!set_white_list_policy_policy_id(&policy, "p00000000001")) {
//       printf("검증 실패\\n"); return;
//   }
// 반환값: true = 검증 성공 및 저장, false = 검증 실패

static inline bool set_white_list_policy_policy_id(TableWhiteListPolicy *policy, const char *value) {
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

static inline bool set_white_list_policy_policy_name(TableWhiteListPolicy *policy, const char *value) {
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

static inline bool set_white_list_policy_domain(TableWhiteListPolicy *policy, const char *value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'domain' is NULL.");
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
    strncpy(policy->domain, value, sizeof(policy->domain) - 1);
    policy->domain[sizeof(policy->domain) - 1] = '\0';
    return true;
}

static inline bool set_white_list_policy_is_apply(TableWhiteListPolicy *policy, int value) {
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

static inline bool set_white_list_policy_creator_id(TableWhiteListPolicy *policy, int value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'creator_id' is NULL.");
        return false;
    }
    policy->creator_id = value;
    return true;
}

static inline bool set_white_list_policy_created_at(TableWhiteListPolicy *policy, const char *value) {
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

static inline bool set_white_list_policy_updator_id(TableWhiteListPolicy *policy, int value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'updator_id' is NULL.");
        return false;
    }
    policy->updator_id = value;
    return true;
}

static inline bool set_white_list_policy_updated_at(TableWhiteListPolicy *policy, const char *value) {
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

static inline bool set_white_list_policy_description(TableWhiteListPolicy *policy, const char *value) {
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

// 간편 삽입 헬퍼
bool insert_table_white_list_policy(MYSQL *conn, const char *insert_sql, const TableWhiteListPolicy *policy);

// WHERE 포함 CRUD 헬퍼
int select_table_white_list_policies(MYSQL *conn,
                                     const char *query,
                                     const TableWhiteListPolicy *cond,
                                     TableWhiteListPolicy **results,
                                     QueryOptions *opts,
                                     MYSQL_FIELD **fields_out,
                                     int *col_count_out);
                                     
bool update_table_white_list_policies(MYSQL *conn,
                                      const char *query,
                                      const TableWhiteListPolicy *data,
                                      QueryOptions *opts);

bool delete_table_white_list_policies(MYSQL *conn,
                                      const char *query,
                                      const TableWhiteListPolicy *cond,
                                      QueryOptions *opts);