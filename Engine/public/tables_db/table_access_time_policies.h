
// table_access_time_policies.h

#pragma once

// #ifndef TABLE_ACCESS_TIME_POLICIES_H
// #define TABLE_ACCESS_TIME_POLICIES_H

#include "db_function.h" // ColumnMapping, TableSchema 타입 사용
#include "column_validation.h"

typedef struct {
    char time_zone_id[9];       // CHAR(8)
    char time_zone_name[101];   // VARCHAR(100)
    int utc;                    // TINYINT
    char start_time[9];         // TIME (HH:MM:SS → 8글자 + '\0')
    char end_time[9];           // TIME
    int days_of_week;           // TINYINT
    int creator_id;             // INT (auth_user id)
    char created_at[27];        // DATETIME(6)
    int updator_id;             // INT (auth_user id)
    char updated_at[27];        // DATETIME(6)
    // char description[2048];     // TEXT
    char *description;   // TEXT → 동적 할당
} TableAccessTimePolicy;

extern TableSchema access_time_policies_schema;

// ====== 각 필드별 Setter 함수들 (타입 세이프 + 검증) ======
//   TableAccessTimePolicy policy;
//   memset(&policy, 0, sizeof(policy));
//   if (!set_access_time_policy_time_zone_id(&policy, "UTC")) { 
//       printf("검증 실패\\n"); return;
//   }
// 반환값: true = 검증 성공 및 저장, false = 검증 실패

static inline bool set_access_time_policy_time_zone_id(TableAccessTimePolicy *policy, const char *value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'time_zone_id' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for time_zone_id is NULL.");
        return false;
    }
    if (!validate_policy_id(value)) {
        LOG_ERROR("Validation failed for time_zone_id: Invalid value '%s'", value);
        return false;
    }
    strncpy(policy->time_zone_id, value, sizeof(policy->time_zone_id) - 1);
    policy->time_zone_id[sizeof(policy->time_zone_id) - 1] = '\0';
    return true;
}

static inline bool set_access_time_policy_time_zone_name(TableAccessTimePolicy *policy, const char *value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'time_zone_name' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for time_zone_name is NULL.");
        return false;
    }
    if (!validate_policy_name(value)) {
        LOG_ERROR("Validation failed for time_zone_name: Invalid value '%s'", value);
        return false;
    }
    strncpy(policy->time_zone_name, value, sizeof(policy->time_zone_name) - 1);
    policy->time_zone_name[sizeof(policy->time_zone_name) - 1] = '\0';
    return true;
}

static inline bool set_access_time_policy_utc(TableAccessTimePolicy *policy, int value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'utc' is NULL.");
        return false;
    }
    policy->utc = value;
    return true;
}

static inline bool set_access_time_policy_start_time(TableAccessTimePolicy *policy, const char *value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'start_time' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for start_time is NULL.");
        return false;
    }
    // TIME 형식: HH:MM:SS (8글자 + 1 null)
    if (strlen(value) != 8) {
        LOG_ERROR("Validation failed for start_time: Invalid length for value '%s'", value);
        return false;
    }
    strncpy(policy->start_time, value, sizeof(policy->start_time) - 1);
    policy->start_time[sizeof(policy->start_time) - 1] = '\0';
    return true;
}

static inline bool set_access_time_policy_end_time(TableAccessTimePolicy *policy, const char *value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'end_time' is NULL.");
        return false;
    }
    if (!value) {
        LOG_ERROR("Input value for end_time is NULL.");
        return false;
    }
    if (strlen(value) != 8) {
        LOG_ERROR("Validation failed for end_time: Invalid length for value '%s'", value);
        return false;
    }
    strncpy(policy->end_time, value, sizeof(policy->end_time) - 1);
    policy->end_time[sizeof(policy->end_time) - 1] = '\0';
    return true;
}

static inline bool set_access_time_policy_days_of_week(TableAccessTimePolicy *policy, int value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'days_of_week' is NULL.");
        return false;
    }
    if (!validate_unsigned_byte(value)) {
        LOG_ERROR("Validation failed for days_of_week: Invalid value '%d'", value);
        return false;
    }
    policy->days_of_week = value;
    return true;
}

static inline bool set_access_time_policy_creator_id(TableAccessTimePolicy *policy, int value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'creator_id' is NULL.");
        return false;
    }
    policy->creator_id = value;
    return true;
}

static inline bool set_access_time_policy_created_at(TableAccessTimePolicy *policy, const char *value) {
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

static inline bool set_access_time_policy_updator_id(TableAccessTimePolicy *policy, int value) {
    if (!policy) {
        LOG_ERROR("Input policy structure for 'updator_id' is NULL.");
        return false;
    }
    policy->updator_id = value;
    return true;
}

static inline bool set_access_time_policy_updated_at(TableAccessTimePolicy *policy, const char *value) {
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

static inline bool set_access_time_policy_description(TableAccessTimePolicy *policy, const char *value) {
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
bool insert_table_access_time_policy(MYSQL *conn, const char *insert_sql, const TableAccessTimePolicy *policy);

int select_table_access_time_policies(  MYSQL *conn,
                                        const char *query,
                                        const TableAccessTimePolicy *cond,
                                        TableAccessTimePolicy **results,
                                        QueryOptions *opts,
                                        MYSQL_FIELD **fields_out,
                                        int *col_count_out);

bool update_table_access_time_policies(MYSQL *conn,
                                       const char *query,
                                       const TableAccessTimePolicy *data,
                                       QueryOptions *opts);