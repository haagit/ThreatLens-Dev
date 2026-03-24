
#include "db_connector.h"   // 커넥션 풀 관련 구조체 및 함수 선언이 포함된 헤더 파일

/**
 * @brief main 함수에서 프로그램의 초기화 작업을 수행합니다.
 */
ConnectionPool *g_pool = NULL;

/**
 * @brief 파일의 전체 내용을 읽어 문자열로 반환하는 내부 함수
 * 
 * @param filepath 읽을 파일의 경로
 * @return 파일 내용을 담은 동적 할당된 문자열, 실패 시 NULL
 */
// #include <stdio.h>
static char* read_sql_file(const char* filepath) {
    FILE* file = fopen(filepath, "r");
    if (!file) {
        // fprintf(stderr, "ERROR: Could not open SQL file: %s\n", filepath);
        LOG_ERROR("SQL 파일을 열 수 없습니다: %s", filepath);
        return NULL;
    }

    // 결과를 담을 버퍼 (동적 확장)
    size_t buffer_size = 1024;
    size_t length = 0;
    char* buffer = malloc(buffer_size);
    if (!buffer) {
        // fprintf(stderr, "ERROR: Could not allocate memory for SQL file content.\n");
        LOG_ERROR("SQL 파일 내용을 위한 메모리를 할당할 수 없습니다.");
        fclose(file);
        return NULL;
    }
    buffer[0] = '\0';

    char line[1024];
    int in_block_comment = 0;
    while (fgets(line, sizeof(line), file)) {
        char processed[2048];
        size_t pw = 0;
        char *p = line;

        while (*p) {
            // 블록 주석 시작 탐지
            if (!in_block_comment && p[0] == '/' && p[1] == '*') {
                in_block_comment = 1;
                p += 2;
                continue;
            }
            // 블록 주석 종료 탐지
            if (in_block_comment && p[0] == '*' && p[1] == '/') {
                in_block_comment = 0;
                p += 2;
                continue;
            }
            // 블록 주석 중이면 문자 건너뛰기
            if (in_block_comment) { p++; continue; }
            // 라인 주석 '--' 탐지 (블록 주석이 아닐 때만)
            if (p[0] == '-' && p[1] == '-') {
                break; // ignore rest of the line
            }
            // 문자 복사
            processed[pw++] = *p++;
            if (pw + 2 >= sizeof(processed)) break;
        }
        processed[pw] = '\0';

        // 앞쪽 공백 제거
        char *trimmed = processed;
        while (*trimmed == ' ' || *trimmed == '\t' || *trimmed == '\n' || *trimmed == '\r') trimmed++;
        if (*trimmed == '\0') continue;

        // 버퍼 용량 확보
        size_t add_len = strlen(trimmed);
        if (length + add_len + 2 > buffer_size) {
            while (length + add_len + 2 > buffer_size) buffer_size *= 2;
            char* new_buffer = realloc(buffer, buffer_size);
            if (!new_buffer) {
                LOG_ERROR("SQL 파일 내용을 위한 메모리를 재할당할 수 없습니다.");
                free(buffer);
                fclose(file);
                return NULL;
            }
            buffer = new_buffer;
        }

        // 처리한 내용을 추가하고 개행 유지
        strcpy(buffer + length, trimmed);
        length += add_len;
        buffer[length++] = '\n';
        buffer[length] = '\0';
    }

    fclose(file);
    return buffer;
}

// 여러 SQL 문을 ; 기준으로 나누어 순서대로 실행
void execute_sql_file(MYSQL* conn, const char* sql_file_path) {
    
    char* sql_script = read_sql_file(sql_file_path);
    if (!sql_script)
    {
        LOG_ERROR("SQL 파일을 읽을 수 없습니다: %s", sql_file_path);
        return;
    }

    char* query = strtok(sql_script, ";");
    while (query != NULL)
    {
        // 앞뒤 공백 제거
        while (*query == ' ' || *query == '\n' || *query == '\t') query++;

        if (*query == '\0')
        {
            query = strtok(NULL, ";");
            continue;
        }

        if (mysql_query(conn, query))
        {
            LOG_ERROR("SQL 쿼리 실행 실패: %s", mysql_error(conn));
        }
        else
        {
            LOG_INFO("SQL 쿼리 성공적으로 실행됨: %s", query);
        }

        query = strtok(NULL, ";");
    }

    free(sql_script);
}

/**
 * @brief packet_detection_logs 테이블이 존재하는지 확인하고, 없으면 SQL 파일을 실행하여 생성합니다.
 * @param pool 커넥션 풀 포인터
 * @param sql_file_path 테이블 생성 SQL이 담긴 파일 경로
 */
void ensure_table_exists(ConnectionPool *pool, const char* sql_file_path) {
    
    MYSQL *conn = get_connection(pool);
    if (!conn)
    {
        // fprintf(stderr, "ERROR: Could not get connection to check table existence.\n");
        LOG_ERROR("테이블 존재 여부를 확인하기 위한 커넥션을 얻을 수 없습니다.");
        return;
    }

    // 1. 테이블 존재 여부 확인
    if (mysql_query(conn, "SHOW TABLES LIKE 'packet_detection_logs'"))
    {
        // fprintf(stderr, "ERROR: Failed to check for table 'packet_detection_logs': %s\n", mysql_error(conn));
        LOG_ERROR("packet_detection_logs 테이블 존재 여부 확인 실패: %s", mysql_error(conn));
        release_connection(pool, conn);
        return;
    }

    MYSQL_RES *result = mysql_store_result(conn);
    my_ulonglong num_rows = mysql_num_rows(result);
    mysql_free_result(result);

    if (num_rows == 0)
    {
        LOG_INFO("packet_detection_logs 테이블이 존재하지 않습니다. %s 파일에서 테이블을 생성합니다.", sql_file_path);
        execute_sql_file(conn, sql_file_path);
    }
    else
    {
        LOG_INFO("packet_detection_logs 테이블이 이미 존재합니다.");
    }
    // 3. 커넥션 반납
    release_connection(pool, conn);
}

/**
 * @brief 커넥션 풀을 초기화하고 데이터베이스 연결을 생성합니다.
 * 
 * @param host 데이터베이스 서버 주소
 * @param user 데이터베이스 사용자 이름
 * @param pass 데이터베이스 비밀번호
 * @param db 연결할 데이터베이스 이름
 * @param port 데이터베이스 포트 번호
 * @param pool_size 생성할 커넥션 풀의 크기 (최대 MAX_POOL_SIZE)
 * @param backoff_seconds 재연결 실패 시 대기할 시간 (초)
 * @return ConnectionPool* 생성된 커넥션 풀 구조체의 포인터
 */
ConnectionPool* init_pool(const char* host, const char* user,
                          const char* pass, const char* db, unsigned int port, int pool_size, int backoff_seconds) {
    // 요청된 풀 크기가 10개를 초과하는지 확인합니다.
    // 요청된 풀 크기가 MAX_POOL_SIZE를 초과하는지 확인하고 제한합니다.
    if (pool_size > MAX_POOL_SIZE) {
        // printf("Warning: Requested pool size %d exceeds maximum of %d. Setting to %d.\n", pool_size, MAX_POOL_SIZE, MAX_POOL_SIZE);
        LOG_WARN("요청된 풀 크기 %d가 최대값 %d를 초과하여 %d로 설정됩니다.", pool_size, MAX_POOL_SIZE, MAX_POOL_SIZE);
        pool_size = MAX_POOL_SIZE;
    }

    // ConnectionPool 구조체의 크기만큼 힙 메모리를 할당하여 포인터를 얻습니다.
    ConnectionPool* pool = malloc(sizeof(ConnectionPool));
    if (!pool) {
        // fprintf(stderr, "ERROR: Failed to allocate memory for ConnectionPool\n");
        LOG_ERROR("ConnectionPool을 위한 메모리 할당 실패");
        return NULL;
    } 

    // 재연결을 위해 접속 정보를 구조체에 저장합니다.
    pool->host = strdup(host);
    pool->user = strdup(user);
    pool->pass = strdup(pass);
    pool->db = strdup(db);
    pool->port = port;
    pool->size = pool_size;
    pool->backoff_seconds = backoff_seconds;
    pool->is_expanding = 0;

    // 스레드 간 동기화를 위해 뮤텍스(lock)를 기본 속성으로 초기화합니다.
    pthread_mutex_init(&pool->lock, NULL);
    
    // 최대 풀 크기(MAX_POOL_SIZE)만큼 반복하며 설정을 진행합니다.
    for (int i = 0; i < MAX_POOL_SIZE; i++) {
        pool->last_failure_time[i] = 0; // 실패 시간 초기화
        if (i < pool_size) {
            // 요청된 크기 내의 슬롯은 정상적으로 DB 연결을 생성합니다.
            
            // [MySQL API] mysql_init
            // MySQL 연결 객체(MYSQL 구조체)를 초기화합니다. NULL을 주면 새 객체를 만들어 반환합니다.
            pool->connections[i] = mysql_init(NULL);
            
            // [MySQL API] mysql_real_connect
            // 초기화된 객체로 실제 DB 서버에 연결을 시도합니다.
            if (mysql_real_connect(pool->connections[i], host, user, pass, db, port, NULL, 0) == NULL) {
                // fprintf(stderr, "DB Connection Failed: %s\n", mysql_error(pool->connections[i]));
                LOG_ERROR("DB 연결 실패: %s", mysql_error(pool->connections[i]));

                // 연결 실패 시 해당 객체를 해제하고 NULL로 설정합니다.
                mysql_close(pool->connections[i]);
                pool->connections[i] = NULL;
                // 실패한 슬롯은 '사용 중(1)'으로 표시하여 get_connection에서 할당되지 않도록 합니다.
                pool->in_use[i] = 1;
            } else {
                // 연결 성공 시 '사용 가능(0)' 상태로 표시합니다.
                pool->in_use[i] = 0;
            }
        } else {
            // 요청된 크기를 벗어나는 슬롯은 NULL로 설정하고
            // 사용하지 않는 슬롯은 NULL로 설정하고 '사용 중'으로 표시하여 할당되지 않게 합니다.
            pool->connections[i] = NULL;
            // '사용 중(1)'으로 마킹하여 get_connection에서 할당되지 않도록 합니다.
            pool->in_use[i] = 1;
        }
    }
    // 초기화가 완료된 커넥션 풀 구조체의 포인터를 반환합니다.
    return pool;
}

/**
 * @brief 커넥션 풀을 백그라운드에서 확장하는 스레드 워커 함수입니다.
 * 
 * 메인 스레드의 속도 저하를 막기 위해 DB 연결(I/O)은 락을 푼 상태에서 수행합니다.
 */
void* expand_pool_worker(void* arg) {
    
    ConnectionPool* pool = (ConnectionPool*) arg;

    // 1. 확장 필요 여부 확인 및 범위 결정 (락)
    pthread_mutex_lock(&pool->lock);
    int current_size = pool->size;
    int new_size = current_size + 10;
    if (new_size > MAX_POOL_SIZE) new_size = MAX_POOL_SIZE;                                         // 최대 크기로 제한

    if (current_size >= new_size) {
        pool->is_expanding = 0;
        pthread_mutex_unlock(&pool->lock);                                                          // 확장 불필요하면 바로 종료.
        return NULL;
    }
    pthread_mutex_unlock(&pool->lock); // DB 연결은 시간이 걸리므로 락을 해제하고 진행

    // printf("[Pool] Expanding pool from %d to %d connections in background...\n", current_size, new_size);
    LOG_INFO("백그라운드에서 풀 확장 중... 현재 크기: %d, 새 크기: %d", current_size, new_size);

    // 2. 새로운 커넥션 생성 (락 해제 - 병목 제거)
    MYSQL* new_conns[MAX_POOL_SIZE];
    int added_count = new_size - current_size;

    for (int i = 0; i < added_count; i++) {
        new_conns[i] = mysql_init(NULL);
        if (new_conns[i]) {
            if (!mysql_real_connect(new_conns[i], pool->host, pool->user, pool->pass, pool->db, pool->port, NULL, 0)) {
                // fprintf(stderr, "[Pool Expansion] Failed to connect: %s\n", mysql_error(new_conns[i]));
                LOG_ERROR("[풀 확장] 연결 실패: %s", mysql_error(new_conns[i]));
                mysql_close(new_conns[i]);
                new_conns[i] = NULL;
            }
        }
    }

    // 3. 풀에 등록 (락 획득)
    pthread_mutex_lock(&pool->lock);
    
    int start_idx = pool->size;
    int actual_limit = start_idx + added_count;
    if (actual_limit > MAX_POOL_SIZE) actual_limit = MAX_POOL_SIZE;

    for (int i = 0; i < (actual_limit - start_idx); i++) {
        int idx = start_idx + i;
        pool->connections[idx] = new_conns[i];
        if (new_conns[i]) {
            pool->in_use[idx] = 0; // 사용 가능
            pool->last_failure_time[idx] = 0;
        } else {
            pool->in_use[idx] = 1; // 실패한 슬롯은 사용 불가 처리 (나중에 check_and_restore가 복구)
            pool->last_failure_time[idx] = time(NULL);
        }
    }
    pool->size = actual_limit;
    pool->is_expanding = 0; // 확장 완료 플래그 해제
    pthread_mutex_unlock(&pool->lock);

    return NULL;
}

/**
 * @brief 풀에서 사용 가능한(비어있는) MariaDB 커넥션을 가져옵니다.
 * 
 * @param pool 커넥션 풀 포인터
 * @return MYSQL* 사용 가능한 커넥션 포인터 (없을 경우 NULL 반환)
 */
MYSQL* get_connection(ConnectionPool* pool) {
    // 여러 스레드가 동시에 풀 상태를 변경하지 못하도록 뮤텍스 락을 겁니다.
    pthread_mutex_lock(&pool->lock);
    
    // 현재 풀 크기(pool->size)만큼만 순회합니다.
    for (int i = 0; i < pool->size; i++) {
        // 만약 현재 인덱스의 커넥션이 사용 중이 아니라면(0이라면)
        if (!pool->in_use[i] && pool->connections[i] != NULL) {
            // 해당 커넥션을 '사용 중(1)' 상태로 변경합니다.
            pool->in_use[i] = 1;

            // [Proactive Expansion] 마지막 슬롯(pool->size - 1)을 사용하게 되었고, 확장이 가능하다면 미리 확장을 트리거합니다.
            if (i == pool->size - 1 && pool->size < MAX_POOL_SIZE && !pool->is_expanding) {
                pool->is_expanding = 1;
                // printf("[Pool] Last connection taken. Triggering background expansion...\n");
                LOG_INFO("마지막 커넥션 사용됨. 백그라운드 확장 트리거됨.");

                // expand_pool_worker를 detached 스레드로 실행
                if (create_detached_thread_db(expand_pool_worker, pool) != 0)
                {
                    // fprintf(stderr, "Failed to create expand_pool_worker thread\n");
                    LOG_ERROR("expand_pool_worker 스레드 생성 실패");
                }
            }

            // 커넥션을 찾았으므로 다른 스레드가 접근할 수 있도록 락을 해제합니다.
            pthread_mutex_unlock(&pool->lock);
            // 확보한 커넥션 객체를 반환합니다.
            return pool->connections[i];
        }
    }
    
    // [Reactive Expansion] 가용한 커넥션이 하나도 없고 확장이 가능하다면 확장을 트리거합니다.
    if (pool->size < MAX_POOL_SIZE && !pool->is_expanding) {
        pool->is_expanding = 1;
        // printf("[Pool] No connections available. Triggering background expansion...\n");
        LOG_INFO("사용 가능한 커넥션 없음. 백그라운드 확장 트리거됨.");
        
        if (create_detached_thread_db(expand_pool_worker, pool) != 0)
        {
            // fprintf(stderr, "Failed to create expand_pool_worker thread\n");
            LOG_ERROR("expand_pool_worker 스레드 생성 실패");
        }
    }

    // 사용 가능한 커넥션이 하나도 없으면 락을 해제하고 NULL을 반환합니다.
    pthread_mutex_unlock(&pool->lock);

    return NULL;
}

/**
 * @brief 사용이 끝난 커넥션을 풀에 반납하여 다른 스레드가 사용할 수 있게 합니다.
 * 
 * @param pool 커넥션 풀 포인터
 * @param conn 반납할 MYSQL 커넥션 포인터
 */
void release_connection(ConnectionPool* pool, MYSQL* conn) {
    // 풀 상태(in_use 배열)를 변경하기 위해 뮤텍스 락을 획득합니다.
    pthread_mutex_lock(&pool->lock);
    
    // 반납하려는 커넥션이 풀의 몇 번째 인덱스에 해당하는지 찾습니다.
    for (int i = 0; i < MAX_POOL_SIZE; i++) {
        // 포인터 주소 비교를 통해 해당 커넥션을 식별합니다.
        if (pool->connections[i] == conn) {
            // 해당 커넥션을 '사용 가능(0)' 상태로 되돌립니다.
            pool->in_use[i] = 0;
            // 커넥션을 찾았으므로 루프를 종료합니다.
            break;
        }
    }
    // 작업이 완료되었으므로 락을 해제합니다.
    pthread_mutex_unlock(&pool->lock);
}

/**
 * @brief 커넥션 풀의 상태를 점검하고, 끊어진 연결이나 미생성된 연결을 복구합니다.
 */
void check_and_restore_pool(ConnectionPool* pool) {

    pthread_mutex_lock(&pool->lock);

    // 확장 작업이 진행 중이라면, 자원 경합을 피하기 위해 이번 주기는 건너뜁니다.
    if (pool->is_expanding) {
        // printf("[Pool Monitor] Pool is expanding. Skipping check to avoid conflict.\n");
        LOG_INFO("풀 확장 중입니다. 충돌 방지를 위해 점검 건너뜁니다.");
        pthread_mutex_unlock(&pool->lock);
        return;
    }

    time_t now = time(NULL);
    
    for (int i = 0; i < pool->size; i++) {
        // 1. 커넥션이 NULL인 경우 (초기화 실패 또는 이전 복구 실패)
        if (pool->connections[i] == NULL) {
            // 백오프: 마지막 실패로부터 일정 시간이 지나지 않았으면 재시도 스킵
            if (pool->last_failure_time[i] > 0 && (now - pool->last_failure_time[i]) < pool->backoff_seconds) {
                continue;
            }

            MYSQL* conn = mysql_init(NULL);
            if (conn) {
                if (mysql_real_connect(conn, pool->host, pool->user, pool->pass, pool->db, pool->port, NULL, 0)) {
                    pool->connections[i] = conn;
                    pool->in_use[i] = 0; // 사용 가능 상태로 설정
                    pool->last_failure_time[i] = 0; // 성공 시 실패 기록 초기화
                    // printf("[Pool Monitor] Restored missing connection at index %d\n", i);
                    LOG_INFO("누락된 커넥션 복구 성공: 인덱스 %d", i);
                } else {
                    mysql_close(conn);
                    // 복구 실패 시 NULL 유지, in_use는 1 유지 (init_pool 로직 따름)
                    pool->last_failure_time[i] = now; // 실패 시간 기록
                }
            }
        }
        // 2. 커넥션이 존재하고 현재 사용 중이 아닌 경우 (상태 점검)
        else if (pool->in_use[i] == 0) {                                                                                            // MySQL 연결 풀(Connection Pool) 안에서 사용하지 않는(in_use[i] == 0) 연결을 검사하고
            if (mysql_ping(pool->connections[i]) != 0) {                                                                            // mysql_ping()으로 해당 연결이 살아 있는지 확인
                // 연결이 끊어진 경우
                // fprintf(stderr, "[Pool Monitor] Connection lost at index %d: %s\n", i, mysql_error(pool->connections[i]));
                mysql_close(pool->connections[i]);
                
                // 재연결 시도
                MYSQL* conn = mysql_init(NULL);
                if (conn && mysql_real_connect(conn, pool->host, pool->user, pool->pass, pool->db, pool->port, NULL, 0)) {
                    pool->connections[i] = conn;
                    // in_use는 이미 0임
                    pool->last_failure_time[i] = 0; // 성공 시 실패 기록 초기화
                    // printf("[Pool Monitor] Reconnected at index %d\n", i);
                    LOG_INFO("커넥션 재연결 성공: 인덱스 %d", i);
                } else {
                    // fprintf(stderr, "[Pool Monitor] Reconnection failed at index %d: %s\n", i, conn ? mysql_error(conn) : "mysql_init failed");
                    LOG_ERROR("커넥션 재연결 실패: 인덱스 %d, 오류: %s", i, conn ? mysql_error(conn) : "mysql_init 실패");
                    if (conn) mysql_close(conn);
                    pool->connections[i] = NULL;
                    pool->in_use[i] = 1; // 사용 불가 처리
                    pool->last_failure_time[i] = now; // 실패 시간 기록
                }
            }
        }
    }
    
    pthread_mutex_unlock(&pool->lock);
}

/**
 * @brief 커넥션 풀을 정리하고 할당된 자원을 해제합니다.
 * 
 * @param pool 해제할 커넥션 풀 포인터
 */
void destroy_pool(ConnectionPool* pool) {

    if (!pool) return;

    // 할당된 모든 커넥션을 닫습니다.
    for (int i = 0; i < MAX_POOL_SIZE; i++) {
        if (pool->connections[i]) {
            mysql_close(pool->connections[i]);
        }
    }

    // 저장된 접속 정보 문자열 해제
    free(pool->host);
    free(pool->user);
    free(pool->pass);
    free(pool->db);

    // 뮤텍스를 파괴하고 메모리를 해제합니다.
    pthread_mutex_destroy(&pool->lock);
    free(pool);
}
