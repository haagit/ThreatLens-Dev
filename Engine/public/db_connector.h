
#pragma once

#include <ctype.h>          // 문자열 검증 시 개별 문자의 속성을 검사하거나 변환하기 위해 필요한 표준 라이브러리 헤더
#include <stddef.h>

#include "engine_define.h"

// MariaDB Connector/C 3.0+ 및 MySQL 8.0.14+ 버전부터는 'my_bool' 대신 C99 표준 'bool'을 사용합니다.
// 이 블록은 최신 라이브러리 버전을 위해 'my_bool'을 'bool'로 정의하여
// 애플리케이션 코드의 하위 호환성을 보장합니다.
// 구버전 라이브러리에서는 'my_bool'이 이미 (일반적으로 'char'로) 정의되어 있으므로,
// 이 블록은 건너뛰게 됩니다.
// #if (defined(MARIADB_VERSION_ID) && MARIADB_VERSION_ID >= 30000) || (defined(LIBMYSQL_VERSION_ID) && LIBMYSQL_VERSION_ID >= 80014)
//     // 최신 커넥터에서는 my_bool을 표준 bool 타입의 별칭으로 사용합니다.
//     typedef bool my_bool;
// #endif
#ifndef MYSQL_CLIENT
typedef bool my_bool;
#endif
// // DB 커넥터 버전 정보 로깅 ( 메인 부분에 넣어서 확인해 보자 )
// #if (defined(MARIADB_VERSION_ID) && MARIADB_VERSION_ID >= 30000) || (defined(LIBMYSQL_VERSION_ID) && LIBMYSQL_VERSION_ID >= 80014)
//     LOG_INFO("MySQL/MariaDB Connector: 최신 버전 (my_bool is bool). Client: %s", mysql_get_client_info());
// #else
//     LOG_INFO("MySQL/MariaDB Connector: 구 버전 (my_bool is char). Client: %s", mysql_get_client_info());
// #endif

#define MAX_POOL_SIZE 30 // 최대 커넥션 풀 크기 (확장 가능)
#define QUEUE_SIZE 1024

/**
 * @brief 커넥션 풀 구조체
 */
typedef struct {
    MYSQL* connections[MAX_POOL_SIZE]; // MySQL 커넥션 객체 배열
    int in_use[MAX_POOL_SIZE];         // 각 커넥션의 사용 여부 플래그 (0: 사용 가능, 1: 사용 중)
    time_t last_failure_time[MAX_POOL_SIZE]; // 재연결 실패 시각 기록 (백오프용)
    pthread_mutex_t lock;   // 스레드 동기화를 위한 뮤텍스
    // 재연결을 위한 접속 정보 저장
    char *host;
    char *user;
    char *pass;
    char *db;
    unsigned int port;
    int size; // 실제 생성된 풀 크기
    int backoff_seconds; // 재연결 시도 대기 시간 (초)
    int is_expanding; // 풀 확장 중인지 여부를 나타내는 플래그
} ConnectionPool;

extern ConnectionPool *g_pool;   		// DB 커넥션 풀 전역 변수로 선언

// static char* read_sql_file(const char* filepath);

// 지정된 테이블이 존재하는지 확인하고, 없으면 SQL 파일을 실행하여 생성하는 함수
void ensure_table_exists(ConnectionPool *pool, const char* sql_file_path);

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
ConnectionPool* init_pool(  const char* host,
                            const char* user, 
                            const char* pass,
                            const char* db,
                            unsigned int port,
                            int pool_size,
                            int backoff_seconds );

/**
 * @brief 커넥션 풀을 백그라운드에서 확장하는 스레드 워커 함수입니다.
 */
void* expand_pool_worker(void* arg);

/**
 * @brief 풀에서 사용 가능한(비어있는) MariaDB 커넥션을 가져옵니다.
 */
MYSQL* get_connection(ConnectionPool* pool);

/**
 * @brief 사용이 끝난 커넥션을 풀에 반납합니다.
 */
void release_connection(ConnectionPool* pool, MYSQL* conn);

/**
 * @brief 커넥션 풀의 상태를 점검하고, 끊어진 연결이나 미생성된 연결을 복구합니다.
 */
void check_and_restore_pool(ConnectionPool* pool);

/**
 * @brief 커넥션 풀을 정리하고 할당된 자원을 해제합니다.
 */
void destroy_pool(ConnectionPool* pool);