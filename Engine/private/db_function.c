
#include "db_function.h"

// 공통 로그 함수
void log_field_value(const char *column_name, void *field_ptr, bool is_pointer, enum enum_field_types mysql_type) {
    if (is_pointer) {
        void *value = *(void **)field_ptr;
        if (value != NULL) {
            switch (mysql_type) {
                case MYSQL_TYPE_LONG:   // int
                    printf("[LOG] %s=%d\n", column_name, *(int *)value);
                    break;
                case MYSQL_TYPE_TINY:   // tinyint
                    printf("[LOG] %s=%d\n", column_name, *(uint8_t *)value);
                    break;
                case MYSQL_TYPE_STRING: // 문자열
                case MYSQL_TYPE_VARCHAR:
                    printf("[LOG] %s=%s\n", column_name, (char *)value);
                    break;
                default:
                    printf("[LOG] %s=<unhandled type>\n", column_name);
                    break;
            }
        } else {
            printf("[LOG] %s=NULL\n", column_name);
        }
    } else {
        // non-pointer
        switch (mysql_type) {
            case MYSQL_TYPE_LONG:
                printf("[LOG] %s=%d\n", column_name, *(int *)field_ptr);
                break;
            case MYSQL_TYPE_TINY:
                printf("[LOG] %s=%d\n", column_name, *(uint8_t *)field_ptr);
                break;
            case MYSQL_TYPE_STRING:
            case MYSQL_TYPE_VARCHAR:
                if (((char *)field_ptr)[0] == '\0') {
                    printf("[LOG] %s=NULL\n", column_name);
                } else {
                    printf("[LOG] %s=%s\n", column_name, (char *)field_ptr);
                }
                break;
            default:
                printf("[LOG] %s=<unhandled type>\n", column_name);
                break;
        }
    }
}

/**
 * @brief 구조체 덤프 헬퍼 ( 예시용 )
 *  구조체(struct_ptr) 안에 들어 있는 필드 값들을 디버깅용으로 출력
 * 
 * @param TableSchema : TableSchema에 정의된 컬럼 매핑(ColumnMapping) 정보를 기반으로, 각 필드의 타입에 맞게 값을 읽어와 로그로 찍는다.
 * @param void *      : 테이블 구조를 기본으로 만들어 놓은 구조체(struct_ptr)의 포인터
 * @result void       : 없음
 * 
 */
void dump_blacklist_policy_struct(TableSchema *schema, void *struct_ptr) {
    LOG_DEBUG("===== Dump struct fields =====");
    for (int i = 0; i < schema->column_count; i++) {
        ColumnMapping *col = &schema->columns[i];
        void *field_ptr = (char*)struct_ptr + col->offset;

        switch (col->mysql_type) {
            case MYSQL_TYPE_LONG: {
                int32_t val = *(int32_t*)field_ptr;
                LOG_DEBUG("Field[%d] %s (INT) = %d", i, col->column_name, val);
                break;
            }
            case MYSQL_TYPE_STRING:
            case MYSQL_TYPE_VARCHAR: {
                char *val = (char*)field_ptr;
                if (val == NULL || val[0] == '\0')
                    LOG_DEBUG("Field[%d] %s (STRING) = NULL/EMPTY", i, col->column_name);
                else
                    LOG_DEBUG("Field[%d] %s (STRING) = '%s'", i, col->column_name, val);
                break;
            }
            case MYSQL_TYPE_TINY: {
                int8_t val = *(int8_t*)field_ptr;
                LOG_DEBUG("Field[%d] %s (TINYINT) = %d", i, col->column_name, val);
                break;
            }
            case MYSQL_TYPE_SHORT: {
                int16_t val = *(int16_t*)field_ptr;
                LOG_DEBUG("Field[%d] %s (SMALLINT) = %d", i, col->column_name, val);
                break;
            }
            case MYSQL_TYPE_LONGLONG: {
                int64_t val = *(int64_t*)field_ptr;
                LOG_DEBUG("Field[%d] %s (BIGINT) = %lld", i, col->column_name, (long long)val);
                break;
            }
            case MYSQL_TYPE_BIT: {
                unsigned char val = *(unsigned char*)field_ptr;
                LOG_DEBUG("Field[%d] %s (BIT) = %d", i, col->column_name, val);
                break;
            }
            default:
                LOG_DEBUG("Field[%d] %s (type=%d) = [unsupported dump]", i, col->column_name, col->mysql_type);
                break;
        }
    }
    LOG_DEBUG("===== End struct dump =====");
}

/**
 * @brief 페이징을 위해 n번째 페이지를 가져오기 위한 QueryOptions 초기화
 * 
 * @param opts        QueryOptions 구조체 포인터
 * @param page_number 가져올 페이지 번호 (1부터 시작)
 * @param page_size   한 페이지에 보여줄 행 개수
 */
void init_paging_options(QueryOptions *opts, int page_number, int page_size) {
    memset(opts, 0, sizeof(QueryOptions));
    opts->max_rows = page_size;
    opts->offset   = (page_number - 1) * page_size;
}

/**
 * @brief 전체 페이지 수 계산
 * 
 * @param conn       MySQL 연결 핸들
 * @param table_name 테이블 이름
 * @param page_size  한 페이지 크기
 * @return 전체 페이지 수 (0이면 데이터 없음)
 */
int get_total_pages(MYSQL *conn, const char *table_name, int page_size) {
    char query[256];
    snprintf(query, sizeof(query), "SELECT COUNT(*) FROM %s", table_name);

    if (mysql_query(conn, query)) {
        fprintf(stderr, "COUNT 쿼리 실패: %s\n", mysql_error(conn));
        return 0;
    }

    MYSQL_RES *res = mysql_store_result(conn);
    if (!res) return 0;

    MYSQL_ROW row = mysql_fetch_row(res);
    int total_rows = row ? atoi(row[0]) : 0;
    mysql_free_result(res);

    return (total_rows + page_size - 1) / page_size;
}

/**
 * @brief NULL로 종료되는 where_cols 문자열 배열의 개수 계산
 * @param where_cols 칼럼 이름 배열 (NULL로 종료)
 * @return where_cols의 원소 개수
 */
int count_where_columns(char **where_cols) {
    int count = 0;
    if (where_cols) {
        while (where_cols[count] != NULL) {
            count++;
        }
    }
    return count;
}

/**
 * @brief 컬럼 매핑 검색 함수
 */
ColumnMapping *find_column_mapping(TableSchema *schema, const char *col_name) {
    for (int i = 0; i < schema->column_count; i++) {
        if (strcasecmp(schema->columns[i].column_name, col_name) == 0) {
            return &schema->columns[i];
        }
    }
    return NULL;
}

// -------------------- INSERT --------------------

// columns 배열과 각 문자열을 안전하게 해제하는 함수
void free_columns(char **columns, int col_count) {
    if (!columns) return;

    for (int i = 0; i < col_count; i++) {
        if (columns[i]) {
            free(columns[i]);
        }
    }
    free(columns);
}

// 
/**
 * @brief INSERT INTO table_name (col1, col2, col3) VALUES (?, ?, ?)형식의 쿼리 분석
 * 
 * columns의 각 원소 해제는 호출하는 쪽에서 해줘야 한다.
 */
char **parse_insert_columns(const char *query, int *col_count) {
    const char *open_paren = strchr(query, '(');
    const char *close_paren = strchr(open_paren, ')'); // 첫 번째 괄호 기준

    if (!open_paren || !close_paren || close_paren <= open_paren) {
        *col_count = 0;
        return NULL;
    }

    size_t len = close_paren - open_paren - 1;
    char *cols_str = strndup(open_paren + 1, len);

    int count = 0;
    char **columns = NULL;
    char *token = strtok(cols_str, ",");
    while (token) {
        // 앞뒤 공백 제거
        while (*token == ' ' || *token == '\t') token++;
        char *end = token + strlen(token) - 1;
        while (end > token && (*end == ' ' || *end == '\t')) {
            *end = '\0';
            end--;
        }

        if (*token != '\0') { // 빈 문자열 방어
            columns = realloc(columns, sizeof(char *) * (count + 1));
            columns[count] = strdup(token);
            count++;
        }

        token = strtok(NULL, ",");
    }

    free(cols_str);
    *col_count = count;
    return columns;
}

// 문자열 컬럼 바인딩 헬퍼 함수 (NULL 허용 버전)
static void bind_string_param_insert(MYSQL_BIND *bind, unsigned long *length, my_bool *is_null, const void *field_ptr, bool is_pointer) {
    const char *str_val = is_pointer ? *(const char **)field_ptr : (const char *)field_ptr;

    if (str_val == NULL || str_val[0] == '\0') {
        // NULL 또는 빈 문자열 → DB에 NULL로 저장
        bind->buffer_type = MYSQL_TYPE_NULL;
        bind->buffer = NULL;
        // *is_null = true;
        *is_null = 1;
        bind->is_null = is_null;
    } else {
        *length = strlen(str_val);
        bind->buffer_type = MYSQL_TYPE_STRING;
        bind->buffer = (char *)str_val;
        bind->buffer_length = *length;
        bind->length = length;
        // *is_null = false;
        *is_null = 0;
        bind->is_null = is_null;
    }
}

static void bind_numeric_param_insert(MYSQL_BIND *bind, my_bool *is_null, const void *field_ptr, const ColumnMapping *col) {

    bind->buffer_type = col->mysql_type;
    if (col->is_pointer) {
        void *value = *(void **)field_ptr;
        if (value == NULL) {
            bind->buffer = NULL;
            // *is_null = true;
            *is_null = 1;
        } else {
            bind->buffer = value;
            // *is_null = false;
            *is_null = 0;
        }
    } else {
        bind->buffer = (void*)field_ptr;
        // *is_null = false;
        *is_null = 0;
    }
    bind->is_unsigned = col->is_unsigned;
    bind->is_null = is_null;
}

/**
 * @brief 
 */
bool insert_table_dynamic(MYSQL *conn, const char *query, void *struct_ptr, TableSchema *schema) {

    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt) {
        LOG_ERROR("Prepared Statement 초기화 실패");
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        LOG_ERROR("Prepare failed: %s", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    int param_count = mysql_stmt_param_count(stmt);
    int col_count;
    char **columns = parse_insert_columns(query, &col_count);

    if (col_count != param_count) {
        LOG_ERROR("Column count mismatch: %d vs %d", col_count, param_count);
        free_columns(columns, col_count);
        mysql_stmt_close(stmt);
        return false;
    }

    MYSQL_BIND *bind = calloc(param_count, sizeof(MYSQL_BIND));
    unsigned long *lengths = calloc(param_count, sizeof(unsigned long));
    // bool *is_nulls = calloc(param_count, sizeof(bool));
    my_bool *is_nulls = calloc(param_count, sizeof(my_bool));

    if (!bind || !lengths || !is_nulls) {
        LOG_ERROR("Failed to allocate memory for bind arrays");
        free(bind); free(lengths); free(is_nulls);
        free_columns(columns, col_count);
        mysql_stmt_close(stmt);
        return false;
    }

    for (int i = 0; i < col_count; i++) {
        ColumnMapping *col = find_column_mapping(schema, columns[i]);
        if (!col) {
            LOG_ERROR("Unknown column: %s", columns[i]);
            free(bind);
            free(lengths);
            free(is_nulls);
            free_columns(columns, col_count);
            mysql_stmt_close(stmt);
            return false;
        }

        void *field_ptr = (char *)struct_ptr + col->offset;
        bool validation_passed = true;

        // 유효성 검사 (NULL 안전 처리)
        if (col->validate) {
            if (col->is_pointer) {
                void *value = *(void **)field_ptr;
                if (value != NULL) {
                    validation_passed = col->validate(value);
                    // LOG_DEBUG("%s null 이 아닌데 통과 ? : %d", col->column_name, validation_passed);
                }
            } else {
                // non-pointer char array가 비어있는 경우, NULL 값으로 간주하고 유효성 검사를 건너뜁니다.
                if ((col->mysql_type == MYSQL_TYPE_STRING || col->mysql_type == MYSQL_TYPE_VARCHAR) && ((char*)field_ptr)[0] == '\0') {
                    validation_passed = true;
                } else {
                    validation_passed = col->validate(field_ptr);
                }
                // LOG_DEBUG("Validation for column '%s' (non-pointer): %s", 
                //           col->column_name, validation_passed ? "PASSED" : "FAILED");
            }
        }

        if (!validation_passed) {
            // if (col->mysql_type == MYSQL_TYPE_STRING) {
            //     const char *str_val = col->is_pointer ? *(const char **)field_ptr : (const char *)field_ptr;
            //     if (str_val == NULL) {
            //         LOG_ERROR("Validation failed for column: %s, value: NULL", col->column_name);
            //     } else {
            //         LOG_ERROR("Validation failed for column: %s, value: '%s' (len=%lu)",
            //                 col->column_name, str_val, strlen(str_val));
            //     }
            // } else if (col->mysql_type == MYSQL_TYPE_DOUBLE) {
            //     double val = *(double *)field_ptr;
            //     LOG_ERROR("Validation failed for column: %s, value: %f", col->column_name, val);
            // } else if (col->mysql_type == MYSQL_TYPE_LONG) {
            //     long val = *(long *)field_ptr;
            //     LOG_ERROR("Validation failed for column: %s, value: %ld", col->column_name, val);
            // } else {
            //     LOG_ERROR("Validation failed for column: %s (unhandled type)", col->column_name);
            // }
            free(bind); free(lengths); free(is_nulls); free_columns(columns, col_count); mysql_stmt_close(stmt); return false;
        }

        memset(&bind[i], 0, sizeof(MYSQL_BIND));

        // 문자열 컬럼 처리
        if (col->mysql_type == MYSQL_TYPE_STRING) {
            bind_string_param_insert(&bind[i], &lengths[i], &is_nulls[i], field_ptr, col->is_pointer);
        }
        // 숫자/기타 타입 처리
        else {
            bind_numeric_param_insert(&bind[i], &is_nulls[i], field_ptr, col);
        }
    }

    if (mysql_stmt_bind_param(stmt, bind)) {
        LOG_ERROR("Bind failed: %s", mysql_stmt_error(stmt));
        free(bind);
        free(lengths);
        free(is_nulls);
        free_columns(columns, col_count);
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt) == 0) {
        if (mysql_commit(conn) == 0) {
//            LOG_INFO("Insert committed!");
        } else {
            LOG_ERROR("Commit failed: %s", mysql_error(conn));
            free(bind);
            free(lengths);
            free(is_nulls);
            free_columns(columns, col_count);
            mysql_stmt_close(stmt);
            return false;
        }
    } else {
        LOG_ERROR("Execute failed: %s", mysql_stmt_error(stmt));
        mysql_rollback(conn);
        free(bind);
        free(lengths);
        free(is_nulls);
        free_columns(columns, col_count);
        mysql_stmt_close(stmt);
        return false;
    }

    free(bind);
    free(lengths);
    free(is_nulls);
    free_columns(columns, col_count);
    mysql_stmt_close(stmt);
    return true;
}

// -------------------- UPDATE --------------------

// UPDATE table_name SET col1=?, col2=?, col3=? WHERE ...
char **parse_update_columns(const char *query, int *col_count) {
    const char *set_pos = strstr(query, "SET");
    const char *where_pos = strstr(query, "WHERE");
    if (!set_pos) {
        *col_count = 0;
        return NULL;
    }

    if (!where_pos) {
        where_pos = query + strlen(query); // WHERE 없으면 끝까지
    }

    // SET ~ WHERE 사이 문자열 추출
    set_pos += 3; // "SET" 건너뛰기
    while (*set_pos == ' ' || *set_pos == '\t') set_pos++;

    size_t len = where_pos - set_pos;
    char *cols_str = strndup(set_pos, len);

    // 토큰 분리
    int count = 0;
    char **columns = NULL;
    char *token = strtok(cols_str, ",");
    while (token) {
        // '=' 앞까지만 컬럼명 추출
        char *eq = strchr(token, '=');
        if (eq) *eq = '\0';

        // 공백 제거
        while (*token == ' ' || *token == '\t') token++;
        char *end = token + strlen(token) - 1;
        while (end > token && (*end == ' ' || *end == '\t')) {
            *end = '\0';
            end--;
        }

        columns = realloc(columns, sizeof(char *) * (count + 1));
        columns[count] = strdup(token);
        count++;

        token = strtok(NULL, ",");
    }

    free(cols_str);
    *col_count = count;
    return columns;
}

bool update_table_dynamic(MYSQL *conn,
                          const char *query,
                          void *struct_ptr,
                          TableSchema *schema,
                          QueryOptions *opts) {
    char **where_columns = NULL;
    int where_col_count = 0;
    if (opts) {
        where_columns = opts->where_cols;
        where_col_count = count_where_columns(where_columns);
    }
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt) {
        // fprintf(stderr, "ERROR: Could not initialize statement.\n");
        LOG_ERROR("Prepared Statement 초기화 실패");
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        // fprintf(stderr, "Prepare failed: %s\n", mysql_stmt_error(stmt));
        LOG_ERROR("Prepared Statement 준비 실패: %s", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    int param_count = mysql_stmt_param_count(stmt);
    int col_count;
    char **columns = parse_update_columns(query, &col_count); 
    // parse_update_columns() → UPDATE 문에서 SET 절 컬럼 추출

    if (col_count + where_col_count != param_count) {
        // fprintf(stderr, "Column count mismatch: %d vs %d\n", col_count + where_col_count, param_count);
        LOG_ERROR("컬럼 수 불일치: %d vs %d", col_count + where_col_count, param_count);
        free(columns);
        mysql_stmt_close(stmt);
        return false;
    }

    MYSQL_BIND *bind = calloc(param_count, sizeof(MYSQL_BIND));
    unsigned long *lengths = calloc(param_count, sizeof(unsigned long));

    int bind_index = 0;

    // SET 절 컬럼 바인딩
    for (int i = 0; i < col_count; i++) {
        ColumnMapping *col = find_column_mapping(schema, columns[i]);
        if (!col) {
            // fprintf(stderr, "Unknown column: %s\n", columns[i]);
            LOG_ERROR("Unknown column: %s", columns[i]);
            free(bind); free(lengths); free(columns);
            mysql_stmt_close(stmt);
            return false;
        }

        void *field_ptr = (char *)struct_ptr + col->offset;

        // if (col->validate && !col->validate(field_ptr)) {
        //     // fprintf(stderr, "Validation failed for %s\n", col->column_name);
        //     LOG_ERROR("Validation failed for %s", col->column_name);
        //     free(bind); free(lengths); free(columns);
        //     mysql_stmt_close(stmt);
        //     return false;
        // }

        bool validation_passed = true;
        // validate 호출 시 NULL 안전 처리
        if (col->validate)
        {
            if (col->is_pointer)
            {
                void* value = *(void**)field_ptr;
                // 포인터 타입의 경우, 포인터가 NULL이 아닐 때만 유효성 검사를 수행합니다.
                // 이렇게 하면 NULL 값을 허용하게 됩니다.
                if (value != NULL)
                {
                    validation_passed = col->validate(value);
                }
            }
            else
            {
                // 포인터가 아닌 타입은 기존과 같이 유효성 검사를 수행합니다.
                validation_passed = col->validate(field_ptr);
            }
        }

        if (!validation_passed)
        {
            free(bind); free(lengths); free_columns(columns, col_count); mysql_stmt_close(stmt); return false;
        }

        memset(&bind[bind_index], 0, sizeof(MYSQL_BIND));
        bind[bind_index].buffer_type = col->mysql_type;
        bind[bind_index].is_unsigned = col->is_unsigned;

        if (col->mysql_type == MYSQL_TYPE_STRING || col->mysql_type == MYSQL_TYPE_VARCHAR) {
            const char *str_val = col->is_pointer ? *(char **)field_ptr : (char *)field_ptr;
            if (str_val) {
                lengths[bind_index] = strlen(str_val);
                bind[bind_index].buffer = (char *)str_val;
            } else {
                lengths[bind_index] = 0;
                bind[bind_index].buffer = NULL;
            }
            bind[bind_index].buffer_length = lengths[bind_index];
            bind[bind_index].length = &lengths[bind_index];
        } else {
            bind[bind_index].buffer = field_ptr;
        }
        bind_index++;
    }

    // WHERE 절 컬럼 바인딩
    for (int i = 0; i < where_col_count; i++) {
        ColumnMapping *col = find_column_mapping(schema, where_columns[i]);
        if (!col) {
            // fprintf(stderr, "Unknown WHERE column: %s\n", where_columns[i]);
            LOG_ERROR("Unknown WHERE column: %s", where_columns[i]);
            free(bind); free(lengths); free(columns);
            mysql_stmt_close(stmt);
            return false;
        }

        void *field_ptr = (char *)struct_ptr + col->offset;

        memset(&bind[bind_index], 0, sizeof(MYSQL_BIND));
        bind[bind_index].buffer_type = col->mysql_type;

        if (col->mysql_type == MYSQL_TYPE_STRING || col->mysql_type == MYSQL_TYPE_VARCHAR) {
            const char *str_val = col->is_pointer ? *(char **)field_ptr : (char *)field_ptr;
            if (str_val) {
                lengths[bind_index] = strlen(str_val);
                bind[bind_index].buffer = (char *)str_val;
            } else {
                lengths[bind_index] = 0;
                bind[bind_index].buffer = NULL;
            }
            bind[bind_index].buffer_length = lengths[bind_index];
            bind[bind_index].length = &lengths[bind_index];
        } else {
            bind[bind_index].buffer = field_ptr;
        }
        bind_index++;
    }

    if (mysql_stmt_bind_param(stmt, bind)) {
        LOG_ERROR("Bind failed: %s", mysql_stmt_error(stmt));
        free(bind); free(lengths); free(columns);
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt) == 0) {
        if (mysql_commit(conn) == 0) {
//            puts("Update committed!\n");
        } else {
            LOG_ERROR("Commit failed: %s", mysql_error(conn));
        }
    } else {
        LOG_ERROR("Execute failed: %s", mysql_stmt_error(stmt));
        mysql_rollback(conn);
        free(bind); free(lengths); free(columns);
        mysql_stmt_close(stmt);
        return false;
    }

    free(bind);
    free(lengths);
    free(columns);
    mysql_stmt_close(stmt);
    return true;
}

// -------------------- SELECT --------------------

// 정수 컬럼 바인딩 (예: is_apply)
static inline void bind_int_param(MYSQL_BIND *bind, int *value) {
    // static bool not_null_flag = 0;
    static my_bool not_null_flag = 0;
    memset(bind, 0, sizeof(MYSQL_BIND));
    bind->buffer_type = MYSQL_TYPE_LONG;
    bind->buffer      = (char *)value;
    bind->is_null     = &not_null_flag;

    //LOG_DEBUG("bind_int_param: 바인딩된 정수 값=%d", *value);
}

// 문자열 컬럼 바인딩 (NULL 허용)
static inline void bind_string_param_select(MYSQL_BIND *bind, const char *value) {
    // static bool is_null_flag = 1;
    // static bool not_null_flag = 0;
    static my_bool is_null_flag = 1;
    static my_bool not_null_flag = 0;

    memset(bind, 0, sizeof(MYSQL_BIND));
    bind->buffer_type = MYSQL_TYPE_STRING;

    if (value == NULL || value[0] == '\0')
    {
        // IS NULL 처리
        bind->buffer        = NULL;
        bind->buffer_length = 0;
        bind->is_null       = &is_null_flag;
        // LOG_DEBUG("bind_string_param_select: 바인딩된 문자열 값=NULL");
    }
    else
    {
        // = ? 처리
        bind->buffer        = (char *)value;
        bind->buffer_length = strlen(value);
        bind->is_null       = &not_null_flag;
        // LOG_DEBUG("bind_string_param_select: 바인딩된 문자열 값='%s' (len=%zu)", value, strlen(value));
    }
}

bool bind_where_params(MYSQL_STMT *stmt,
                       TableSchema *schema,
                       void *struct_ptr,
                       char **columns,
                       int col_count)
{
    // LOG_DEBUG("[바인딩] 시작");

    // 실제 쿼리문 내 ? 개수 확인
    unsigned int param_count = mysql_stmt_param_count(stmt);
    // LOG_DEBUG("쿼리문 내 ? 개수: %u", param_count);

    if (param_count == 0) {
        LOG_DEBUG("바인딩할 파라미터 없음");
        return true;
    }

    MYSQL_BIND *param = calloc(param_count, sizeof(MYSQL_BIND));
    if (!param) {
        LOG_ERROR("Could not allocate param array.");
        return false;
    }

    // ? 개수만큼만 바인딩 수행
    for (unsigned int i = 0; i < param_count && i < (unsigned int)col_count; i++) {
        ColumnMapping *col = find_column_mapping(schema, columns[i]);
        if (!col) {
            LOG_ERROR("Unknown column in WHERE: %s", columns[i]);
            continue; // ❗ 불필요한 컬럼은 무시
        }

        void *field_ptr = (char *)struct_ptr + col->offset;

        if (col->mysql_type == MYSQL_TYPE_LONG || col->mysql_type == MYSQL_TYPE_TINY) {
            // int val = *(int*)field_ptr;
            // LOG_DEBUG("bind_where_params: param[%u] column=%s, value(int)=%d", i, col->column_name, val);
            bind_int_param(&param[i], (int *)field_ptr);
        }
        else if (col->mysql_type == MYSQL_TYPE_STRING || col->mysql_type == MYSQL_TYPE_VARCHAR) {
            // char *val = (char*)field_ptr;
            // LOG_DEBUG("bind_where_params: param[%u] column=%s, value(string)='%s'", i, col->column_name, val ? val : "(null)");
            bind_string_param_select(&param[i], (char *)field_ptr);
        }
    }

    if (mysql_stmt_bind_param(stmt, param)) {
        LOG_ERROR("Bind param failed: %s", mysql_stmt_error(stmt));
        free(param);
        return false;
    }
    // LOG_DEBUG("총 바인딩된 파라미터 개수: %u", param_count);
    free(param);
    // LOG_DEBUG("[바인딩] 끝");
    return true;
}

// 문자열 컬럼 결과 매핑
static inline void map_string_result(void *dest_ptr, size_t field_extent,
                                     MYSQL_BIND *bind) {
    unsigned long copy_len = (bind->length) ? *bind->length : 0;
    if (bind->is_null && *bind->is_null) copy_len = 0;

    if (copy_len == 0) {
        ((char*)dest_ptr)[0] = '\0';
        return;
    }

    size_t to_copy = (copy_len >= field_extent) ? field_extent - 1 : copy_len;
    memcpy(dest_ptr, bind->buffer, to_copy);
    ((char*)dest_ptr)[to_copy] = '\0';
}

// 문자열 포인터 컬럼 결과 매핑
static inline void map_string_pointer_result(char **dest_ptr,
                                             MYSQL_BIND *bind) {
    unsigned long copy_len = (bind->length) ? *bind->length : 0;
    if (bind->is_null && *bind->is_null) copy_len = 0;

    if (copy_len == 0) {
        *dest_ptr = NULL;
        return;
    }

    *dest_ptr = malloc(copy_len + 1);
    if (!*dest_ptr) {
        LOG_ERROR("map_string_pointer_result: malloc 실패");
        return;
    }
    memcpy(*dest_ptr, bind->buffer, copy_len);
    (*dest_ptr)[copy_len] = '\0';
}

// 정수 컬럼 결과 매핑
static inline void map_int_result(int *dest_ptr, MYSQL_BIND *bind) {
    if (bind->is_null && *bind->is_null) {
        *dest_ptr = 0;
    } else {
        *dest_ptr = *(int*)bind->buffer;
    }
}

// 공통 결과 매핑 함수
static inline void map_column_result(ColumnMapping *col,
                                     MYSQL_BIND *bind,
                                     void *dest_ptr,
                                     size_t field_extent) {

    unsigned long copy_len = (bind->length) ? *bind->length : 0;
    if (bind->is_null && *bind->is_null) copy_len = 0;

    // LOG_DEBUG("map_column_result: 컬럼 %s, mysql_type=%d, is_pointer=%d, copy_len=%lu, field_extent=%zu",
    //           col->column_name, col->mysql_type, col->is_pointer, copy_len, field_extent);

    if (col->mysql_type == MYSQL_TYPE_STRING || col->mysql_type == MYSQL_TYPE_VARCHAR) {
        if (col->is_pointer) {
            char **out_ptr = (char**)dest_ptr;
            if (copy_len > 0) {
                *out_ptr = malloc(copy_len + 1);
                if (!*out_ptr) {
                    LOG_ERROR("map_column_result: malloc 실패 (컬럼 %s)", col->column_name);
                    return;
                }
                memcpy(*out_ptr, bind->buffer, copy_len);
                (*out_ptr)[copy_len] = '\0';
                // LOG_DEBUG("map_column_result: 컬럼 %s 문자열 포인터 복사 완료 len=%lu", col->column_name, copy_len);
            } else {
                *out_ptr = NULL;
                // LOG_DEBUG("map_column_result: 컬럼 %s 문자열 포인터 NULL 설정", col->column_name);
            }
        } else {
            size_t to_copy = (copy_len >= field_extent) ? field_extent - 1 : copy_len;
            memcpy(dest_ptr, bind->buffer, to_copy);
            ((char*)dest_ptr)[to_copy] = '\0';
            // LOG_DEBUG("map_column_result: 컬럼 %s 문자열 필드 복사 완료 len=%zu", col->column_name, to_copy);
        }
    }
    else if (col->mysql_type == MYSQL_TYPE_LONG) {
        if (copy_len == 0) {
            *(int*)dest_ptr = 0;
            // LOG_DEBUG("map_column_result: 컬럼 %s 정수 NULL → 기본값 0", col->column_name);
        } else {
            *(int*)dest_ptr = *(int*)bind->buffer;
            // LOG_DEBUG("map_column_result: 컬럼 %s 정수 값 복사 완료", col->column_name);
        }
    }
    else {
        size_t to_copy = (copy_len > field_extent) ? field_extent : copy_len;
        memcpy(dest_ptr, bind->buffer, to_copy);
        // LOG_DEBUG("map_column_result: 컬럼 %s 일반 필드 복사 완료 len=%zu", col->column_name, to_copy);
    }
}

static void process_row_callback(TableSchema *schema,
                                 MYSQL_BIND *bind,
                                 void *rowbuf,
                                 void (*row_callback)(void*,void*),
                                 void *ctx,
                                 MYSQL_FIELD *fields,
                                 int col_count) {
    for (int i = 0; i < col_count; i++) {
        const char *col_name = fields[i].name;
        ColumnMapping *col = find_column_mapping(schema, col_name);

        if (!col) {
            LOG_ERROR("process_row_callback: 컬럼 매핑 실패 - %s", col_name);
            continue;
        }
        if (!bind[i].buffer) {
            LOG_ERROR("process_row_callback: bind[%d].buffer NULL (컬럼 %s)", i, col_name);
            continue;
        }

        void *dest_ptr = (char*)rowbuf + col->offset;

        unsigned long copy_len = (bind[i].length) ? *bind[i].length : 0;
        if (!bind[i].length)
            LOG_ERROR("process_row_callback: bind[%d].length NULL (컬럼 %s)", i, col_name);
        if (bind[i].is_null && *bind[i].is_null) copy_len = 0;

        // next_offset 계산
        size_t next_offset = schema->struct_size;
        for (size_t j = 0; j < schema->column_count; j++) {
            if (&schema->columns[j] == col && j + 1 < schema->column_count) {
                next_offset = schema->columns[j + 1].offset;
                break;
            }
        }
        size_t field_extent = next_offset - col->offset;

        LOG_DEBUG("process_row_callback: 컬럼 %s, copy_len=%lu, field_extent=%zu",
                  col_name, copy_len, field_extent);

        // 공통 매핑 함수 호출
        map_column_result(col, &bind[i], dest_ptr, field_extent);
    }

    row_callback(rowbuf, ctx);
}

static int process_row_array(TableSchema *schema,
                             MYSQL_BIND *bind,
                             void **results_out,
                             int count,
                             int *capacity,
                             int max_rows,
                             MYSQL_FIELD *fields,
                             int col_count) {
    // LOG_DEBUG("process_row_array: 시작 count=%d, capacity=%d, max_rows=%d, col_count=%d, schema_col_count=%zu",
    //           count, *capacity, max_rows, col_count, schema->column_count);

    if (count >= *capacity) {
        if (max_rows > 0) {
            // LOG_WARN("process_row_array: max_rows 제한 도달 (%d)", max_rows);
            return count;
        }
        *capacity *= 2;
        // LOG_DEBUG("process_row_array: realloc 시도, 새로운 capacity=%d", *capacity);
        void *tmp = realloc(*results_out, (*capacity) * schema->struct_size);
        if (!tmp) {
            LOG_ERROR("process_row_array: realloc 실패");
            return count;
        }
        *results_out = tmp;
    }

    void *dest_row = (char*)*results_out + (count * schema->struct_size);

    for (int i = 0; i < col_count; i++) {
        const char *col_name = fields[i].name;
        // LOG_DEBUG("process_row_array: 컬럼[%d]=%s 처리 시작", i, col_name);
        ColumnMapping *col = find_column_mapping(schema, col_name);
        if (!col) {
            LOG_ERROR("process_row_array: 스키마에 없는 컬럼 %s", col_name);
            continue;
        }

        if (!bind[i].buffer) {
            LOG_ERROR("process_row_array: bind[%d].buffer NULL (컬럼 %s)", i, col_name);
            continue;
        }

        void *dest_ptr = (char*)dest_row + col->offset;

        // unsigned long copy_len = (bind[i].length) ? *bind[i].length : 0;
        // if (!bind[i].length)
        //     LOG_WARN("process_row_array: bind[%d].length NULL (컬럼 %s)", i, col_name);

        // if (bind[i].is_null && *bind[i].is_null) {
        //     LOG_DEBUG("process_row_array: 컬럼 %s 값이 NULL", col_name);
        //     copy_len = 0;
        // }

        // LOG_DEBUG("process_row_array: 매핑된 컬럼 %s offset=%zu mysql_type=%d is_pointer=%d copy_len=%lu",
        //           col_name, col->offset, col->mysql_type, col->is_pointer, copy_len);

        // next_offset 계산
        size_t next_offset = schema->struct_size;
        for (size_t j = 0; j < schema->column_count; j++) {
            if (&schema->columns[j] == col && j + 1 < schema->column_count) {
                next_offset = schema->columns[j + 1].offset;
                break;
            }
        }
        size_t field_extent = next_offset - col->offset;
        // LOG_DEBUG("process_row_array: 컬럼 %s field_extent=%zu next_offset=%zu", col_name, field_extent, next_offset);

        // 공통 매핑 함수 호출
        map_column_result(col, &bind[i], dest_ptr, field_extent);
    }

    // LOG_DEBUG("process_row_array: 행 저장 완료 count=%d -> %d", count, count + 1);
    return count + 1;
}

// 핵심 동작 흐름

//     스키마 정의 (TableSchema)

//         테이블 이름, 컬럼 개수, 각 컬럼의 매핑 정보(ColumnMapping 배열), 구조체 크기를 포함.
//         ColumnMapping에는 DB 컬럼명, MySQL 타입, 구조체 내 오프셋, 검증 함수, 포인터 여부 등이 들어 있음.

//     쿼리 준비

//         mysql_stmt_prepare로 SQL을 준비.
//         WHERE 조건이 있으면 bind_where_params를 통해 struct_ptr의 값을 바인딩.

//     결과 바인딩

//         mysql_stmt_field_count로 컬럼 개수를 확인하고, 스키마와 일치하는지 검증.
//         각 컬럼 타입에 맞는 버퍼를 할당하고 mysql_stmt_bind_result로 결과를 바인딩.

//     결과 가져오기

//         mysql_stmt_execute 실행 후 mysql_stmt_fetch 반복.
//         결과를 구조체 배열(results_out)에 복사하거나, 콜백 모드라면 row_callback 호출.
//         문자열 컬럼은 is_pointer 여부에 따라 malloc으로 동적 할당하거나 구조체 내 고정 버퍼에 복사.

//     메모리 관리

//         루프 종료 후 버퍼 해제.
//         결과 구조체 배열은 calloc/realloc으로 관리.

size_t get_buffer_size(enum enum_field_types type)
{
    switch (type)
    {
        case MYSQL_TYPE_STRING:   return 1024;
        case MYSQL_TYPE_LONG:     return sizeof(int);
        case MYSQL_TYPE_TINY:     return sizeof(char);
        case MYSQL_TYPE_LONGLONG: return sizeof(long long);
        case MYSQL_TYPE_DOUBLE:   return sizeof(double);
        default:                  return 1024;
    }
}

int select_table_dynamic(MYSQL *conn,
                         const char *query,
                         TableSchema *schema,
                         void *struct_ptr,       // WHERE 조건 값이 들어있는 구조체
                         void **results_out,     // 결과를 담을 구조체 포인터의 주소
                         QueryOptions *opts,
                         MYSQL_FIELD **fields_out,
                         int *col_count_out) {
    int max_rows = 0, offset = 0, fetch_mode = FETCH_MODE_ARRAY;
    void (*row_callback)(void*,void*) = NULL;
    void *ctx = NULL;
    char **where_columns = NULL;
    int where_col_count = 0;

    if (opts) {
        max_rows = opts->max_rows;
        offset = opts->offset;
        fetch_mode = opts->fetch_mode;
        row_callback = opts->row_callback;
        ctx = opts->ctx;
        where_columns = opts->where_cols;
    }

    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt) {
        LOG_ERROR("Could not initialize statement");
        return -1;
    }
    // LOG_DEBUG( "prepare query : %s", query );
    // dump_blacklist_policy_struct(schema, struct_ptr);
    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        LOG_ERROR("Prepare failed: %s", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return -1;
    }

    if (where_columns) {
        where_col_count = count_where_columns(where_columns);
        if (where_col_count > 0) {
            // LOG_DEBUG( "bind_where_prarams where col count : %s", where_col_count );
            if (!bind_where_params(stmt, schema, struct_ptr, where_columns, where_col_count)) {
                mysql_stmt_close(stmt);
                return -1;
            }
        }
    }

    MYSQL_RES *meta = mysql_stmt_result_metadata(stmt);
    if (!meta) {
        LOG_ERROR("Could not get result metadata");
        mysql_stmt_close(stmt);
        return -1;
    }

    MYSQL_FIELD *fields = mysql_fetch_fields(meta);
    int col_count = mysql_stmt_field_count(stmt);

    if (col_count > schema->column_count) {
        LOG_ERROR("Column count mismatch: %d vs %zu", col_count, schema->column_count);
        mysql_free_result(meta);
        mysql_stmt_close(stmt);
        return -1;
    }

    MYSQL_BIND *bind = calloc(col_count, sizeof(MYSQL_BIND));
    unsigned long *lengths = calloc(col_count, sizeof(unsigned long));
    // bool* is_nulls = calloc(col_count, sizeof(bool));
    my_bool* is_nulls = calloc(col_count, sizeof(my_bool));
    if (!bind || !lengths || !is_nulls) {
        LOG_ERROR("Could not allocate bind/length arrays");
        free(bind); free(lengths); free(is_nulls);
        mysql_free_result(meta);
        mysql_stmt_close(stmt);
        return -1;
    }

    for (int i = 0; i < col_count; i++) {
        const char *col_name = fields[i].name;
        ColumnMapping *col = find_column_mapping(schema, col_name);
        if (!col) {
            LOG_ERROR("스키마에 없는 컬럼: %s", col_name);
            continue;
        }

        memset(&bind[i], 0, sizeof(MYSQL_BIND));
        bind[i].buffer_type = col->mysql_type;
        size_t buf_size = get_buffer_size(col->mysql_type);
        bind[i].is_unsigned = col->is_unsigned;
        bind[i].buffer = malloc(buf_size);
        bind[i].buffer_length = buf_size;
        bind[i].length = &lengths[i];
        bind[i].is_null = &is_nulls[i];
    }

    if (mysql_stmt_bind_result(stmt, bind)) {
        LOG_ERROR("Bind result failed: %s", mysql_stmt_error(stmt));
        for (int i = 0; i < col_count; i++) free(bind[i].buffer);
        free(bind); free(lengths); free(is_nulls);
        mysql_free_result(meta);
        mysql_stmt_close(stmt);
        return -1;
    }

    if (mysql_stmt_execute(stmt)) {
        LOG_ERROR("Execute failed: %s", mysql_stmt_error(stmt));
        for (int i = 0; i < col_count; i++) free(bind[i].buffer);
        free(bind); free(lengths); free(is_nulls);
        mysql_free_result(meta);
        mysql_stmt_close(stmt);
        return -1;
    }

    int capacity = (max_rows > 0) ? max_rows : 16;
    if (*results_out == NULL) {
        *results_out = calloc(capacity, schema->struct_size);
        if (!*results_out) {
            LOG_ERROR("Out of memory in select_table_dynamic");
            for (int i = 0; i < col_count; i++) free(bind[i].buffer);
            free(bind); free(lengths); free(is_nulls);
            mysql_free_result(meta);
            mysql_stmt_close(stmt);
            return -1;
        }
    }

    int count = 0;
    char *rowbuf = NULL;
    if (fetch_mode == FETCH_MODE_CALLBACK && row_callback) {
        rowbuf = malloc(schema->struct_size);
    }

    int fetch_result;
    while ((fetch_result = mysql_stmt_fetch(stmt)) == 0) {
        // printf("DEBUG: fetch_result=%d, count=%d\n", fetch_result, count);
        // printf("DEBUG: fetching row 카운트 %d, max %d\n", count, max_rows );
        if (offset > 0) { offset--; continue; }
        if (max_rows > 0 && count >= max_rows)
        {
            // printf("DEBUG: reached max_rows=%d\n", max_rows);
            break;
        }

        if (fetch_mode == FETCH_MODE_CALLBACK && row_callback) {
            process_row_callback(schema, bind, rowbuf, row_callback, ctx, fields, col_count);
            // count++; // ✅ 콜백 모드에서도 count 증가
            // printf( "여기는 콜백\n" );
        } else {
            count = process_row_array(schema, bind, results_out,
                                      count, &capacity, max_rows,
                                      fields, col_count);
                // printf( "여기는 배열\n" );
        }
    }
    // printf("DEBUG: total fetched=%d\n", count);
    // printf("DEBUG: last fetch_result=%d\n", fetch_result);

    if (rowbuf) free(rowbuf);

    for (int i = 0; i < col_count; i++) free(bind[i].buffer);
    free(bind); free(lengths); free(is_nulls);
    mysql_free_result(meta);
    mysql_stmt_close(stmt);

    // 추가: 호출부에서 사용할 수 있도록 반환
    *fields_out = fields;
    *col_count_out = col_count;

    return count;
}

// -------------------- DELETE --------------------

// DELETE용 파서
char **parse_delete_columns(const char *query, int *col_count) {
    const char *where = strstr(query, "WHERE");
    if (!where) return NULL;

    char *conds = strdup(where + 5);
    char *token = strtok(conds, "AND");
    char **result = NULL;
    int count = 0;

    while (token) {
        char *eq = strchr(token, '=');
        if (eq) *eq = '\0';
        while (*token == ' ' || *token == '\t') token++;
        result = realloc(result, sizeof(char*) * (count + 1));
        result[count++] = strdup(token);
        token = strtok(NULL, "AND");
    }

    *col_count = count;
    free(conds);
    return result;
}

bool delete_table_dynamic(MYSQL *conn,
                          const char *query,
                          void *struct_ptr,
                          TableSchema *schema,
                          QueryOptions *opts) {
    char **where_columns = NULL;
    int where_col_count = 0;
    if (opts) {
        where_columns = opts->where_cols;
        where_col_count = count_where_columns(where_columns);
    }

    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (!stmt) {
        // fprintf(stderr, "ERROR: Could not initialize statement.\n");
        LOG_ERROR("Could not initialize statement");
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        LOG_ERROR("Prepare failed: %s", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    int param_count = mysql_stmt_param_count(stmt);
    if (param_count != where_col_count) {
        // fprintf(stderr, "WHERE column count mismatch: %d vs %d\n", where_col_count, param_count);
        LOG_ERROR("WHERE column count mismatch: %d vs %d", where_col_count, param_count);
        mysql_stmt_close(stmt);
        return false;
    }

    MYSQL_BIND *bind = calloc(param_count, sizeof(MYSQL_BIND));
    unsigned long *lengths = calloc(param_count, sizeof(unsigned long));

    for (int i = 0; i < where_col_count; i++) {
        ColumnMapping *col = find_column_mapping(schema, where_columns[i]);
        if (!col) {
            // fprintf(stderr, "Unknown WHERE column: %s\n", where_columns[i]);
            LOG_ERROR("Unknown WHERE column: %s", where_columns[i]);
            free(bind); free(lengths);
            mysql_stmt_close(stmt);
            return false;
        }

        void *field_ptr = (char *)struct_ptr + col->offset;

        memset(&bind[i], 0, sizeof(MYSQL_BIND));
        bind[i].buffer_type = col->mysql_type;

        if (col->mysql_type == MYSQL_TYPE_STRING || col->mysql_type == MYSQL_TYPE_VARCHAR) {
            const char *str_val;
            if (col->is_pointer) {
                str_val = *(char **)field_ptr;
            } else {
                str_val = (char *)field_ptr;
            }
            if (str_val) {
                lengths[i] = strlen(str_val);
                bind[i].buffer = (char *)str_val;
            } else {
                lengths[i] = 0;
                bind[i].buffer = NULL;
            }
            bind[i].buffer_length = lengths[i];
            bind[i].length = &lengths[i];
        } else {
            bind[i].buffer = field_ptr;
        }
    }

    if (mysql_stmt_bind_param(stmt, bind)) {
        LOG_ERROR("Bind failed: %s", mysql_stmt_error(stmt));
        free(bind); free(lengths);
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt) == 0) {
        if (mysql_commit(conn) == 0) {
            puts("Delete committed!\n");
        } else {
            LOG_ERROR("Commit failed: %s", mysql_error(conn));
        }
    } else {
        LOG_ERROR("Execute failed: %s", mysql_stmt_error(stmt));
        mysql_rollback(conn);
        free(bind); free(lengths);
        mysql_stmt_close(stmt);
        return false;
    }

    free(bind);
    free(lengths);
    mysql_stmt_close(stmt);
    return true;
}
