#pragma once
#include <time.h>
#include <pthread.h>
#include <stdarg.h>

void update_time(void);

time_t get_now(void);

// --------------- 로깅 함수 --------------- //
/**
 * @brief 로거 시스템을 초기화하거나 새로운 날짜의 로그 파일을 오픈합니다.
 * * @details 기존에 열려 있는 로그 파일이 있다면 닫고, 현재 날짜를 기준으로 
 * 새로운 파일명(system_log_YYYY-MM-DD.txt)을 생성하여 오픈합니다.
 * 매개변수로 전달된 file_path를 전역 변수 g_log_path에 저장합니다.
 * * @param file_path 로그 파일이 저장될 디렉토리 경로. 
 * NULL을 전달할 경우 기존에 설정된 g_log_path를 유지합니다 (로테이션 시 유용).
 * * @return int 성공 시 0, 실패 시 -1을 반환합니다.
 */
int init_logger(const char* file_path);

/**
 * @brief 열려 있는 로그 파일 자원 해제
 */
void close_logger(void);

/**
 * @brief 가변 인자를 지원하는 포맷팅된 로그를 기록합니다.
 * * @details 날짜/시간 정보를 포함한 헤더와 사용자 메시지를 기록하며, 
 * 매 호출 시 자정이 지났는지 확인하여 자동으로 로그 로테이션(init_logger)을 수행합니다.
 * 멀티스레드 환경에서 안전하게 기록하기 위해 내부적으로 g_log_mutex를 사용합니다.
 * * @param level 로그 레벨 (예: "INFO", "ERROR", "DEBUG" 등)
 * @param file  로그가 호출된 파일명 (__FILE__)
 * @param func  로그가 호출된 함수명 (__func__)
 * @param line  로그가 호출된 라인 번호 (__LINE__)
 * @param fmt   printf 스타일의 포맷 문자열
 * @param ...   포맷 문자열에 대응하는 가변 인자 리스트
 * * @return void
 */
void write_log(const char* level, const char* file, const char* func, int line, const char* fmt, ...);
// ========================================= //

// --------------- 쓰레드 함수 --------------- //
/**
 * @brief 스레드 관리에 필요한 속성(Attribute) 초기화
 * @return 성공 시 0, 실패 시 -1
 */
int init_thread_attr(void);

/**
 * @brief 사용이 끝난 스레드 속성 자원 해제
 * @return 모두 성공 시 0, 하나라도 실패 시 -1
 */
int destroy_thread_attr(void);

/**
 * @brief 스레드 생성 및 해당 스레드용 뮤텍스 초기화를 동시에 수행
 * @param out_t_id 생성된 스레드의 식별자(ID)를 저장할 포인터
 * @param func     스레드에서 실행할 루틴 (함수 포인터)
 * @param arg      스레드 함수에 전달할 인자 (구조체 주소 등)
 * @param out_mutex 스레드와 함께 초기화할 뮤텍스 포인터 (필요 없으면 NULL)
 * @param use_attr 글로벌 attr을 사용할지 여부. 사용하면 1, 아니면 0
 * @return         성공 시 0, 실패 시 -1
 */
int create_thread(pthread_t* out_t_id, void* (*func)(void*), void* arg, pthread_mutex_t* out_mutex, int use_attr);

/**
 * @brief 커넥션 풀에서 detached 상태로 스레드를 생성하는 유틸리티 함수
 *  ( detached 스레드는 종료 시 자동으로 자원을 해제하므로, join이 필요 없습니다. )
 * @param start_routine 스레드에서 실행할 함수 포인터
 * @param arg start_routine에 전달할 인자 포인터
 * @return 0이면 성공, 그 외는 에러 코드
 */
int create_detached_thread_db(void *(*start_routine)(void *), void *arg);
// =========================================== //

// --------------- 해쉬 함수 --------------- //
/**
 * @brief 문자열을 해시 값으로 변환 후 테이블 크기에 맞게 인덱스를 반환합니다. (djb2)
 * @param str 변환할 도메인 문자열
 * @param table_size 해시 테이블의 크기 (나머지 연산의 기준)
 * @return unsigned int 계산된 테이블 인덱스
 */
unsigned int get_hash_index(const char* str, unsigned int table_size);
// ========================================= //
