#define _POSIX_C_SOURCE 200809L
#include "engine_function.h"
#include "engine_macro.h"
#include <stdio.h>
#include <string.h>
#include <stdatomic.h>

static char g_log_path[256] = "./logs";
static FILE* g_log_file = NULL;
static char g_current_log_date[11] = {0}; // "YYYY-MM-DD" 저장
static pthread_mutex_t g_log_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_attr_t g_pthread_attr;
static atomic_long g_current_time;

void update_time(void)
{
	atomic_store(&g_current_time, (long)time(NULL));
}

time_t get_now(void)
{
	return (time_t)atomic_load(&g_current_time);
}

int init_logger(const char* file_path)
{
	// 1. 기존 리소스 정리
	if (g_log_file != NULL)
	{
		fclose(g_log_file);
		g_log_file = NULL; // 댕글링 포인터 방지를 위해 NULL 처리
	}

	// 2. 로그 저장 디렉토리 경로 복사 및 검증
	if (file_path != NULL)
	{
		strncpy(g_log_path, file_path, sizeof(g_log_path) - 1);
		g_log_path[sizeof(g_log_path) - 1] = '\0';
	}

	// 3. 로테이션 기준이 될 현재 날짜 획득
	update_time();
	time_t now = get_now();
	struct tm tm_info;
	if (localtime_r(&now, &tm_info) == NULL)
	{
		perror("localtime_r failed");
		return -1;
	}

	// 날짜 문자열 생성 (YYYY-MM-DD)
	snprintf(g_current_log_date, sizeof(g_current_log_date), "%04d-%02d-%02d",
			tm_info.tm_year + 1900, tm_info.tm_mon + 1, tm_info.tm_mday);

	// 4. 전체 파일 경로 생성
	char full_path[512] = {0};
	snprintf(full_path, sizeof(full_path), "%s/system_log_%s.txt",
			g_log_path, g_current_log_date);

	// 파일을 'Append' 모드로 오픈 (기존 로그 뒤에 덧붙임)
	g_log_file = fopen(full_path, "a");
	if (g_log_file == NULL)
	{
		perror("Failed to open log file");
		return -1;
	}

    fprintf(g_log_file, "[INIT] Logger started at %s\n", full_path);
    fflush(g_log_file);

	return 0;
}

void close_logger(void)
{
	if (g_log_file != NULL)
	{
		fclose(g_log_file);
		g_log_file = NULL; // 댕글링 포인터 방지를 위해 NULL 처리
	}
	pthread_mutex_destroy(&g_log_mutex);
}

void write_log(const char* level, const char* file, const char* func, int line, const char* fmt, ...)
{
	// 로거가 초기화(init)되지 않았거나 파일 포인터가 없으면 기록하지 않음
	if (g_log_file == NULL)
		return;
	
	// 1. 현재 시간 및 날짜 정보 획득
	update_time();
	time_t now = get_now();
	struct tm tm_info;
	if (localtime_r(&now, &tm_info) == NULL)
	{
		perror("localtime_r failed");
		return;
	}

	// 날짜 비교를 위한 임시 문자열 생성 (YYYY-MM-DD)
	char now_date[11];
	snprintf(now_date, sizeof(now_date), "%04d-%02d-%02d",
			tm_info.tm_year + 1900, tm_info.tm_mon + 1, tm_info.tm_mday);

	// 여러 스레드가 동시에 로그를 남길 때 파일 꼬임을 방지하기 위해 뮤텍스 잠금
	pthread_mutex_lock(&g_log_mutex);

	/* * 2. 날짜별 로테이션 체크 
     * 저장된 날짜(g_current_log_date)와 현재 날짜(now_date)가 다르면 자정이 지난 것으로 판단
     */
	if (strncmp(g_current_log_date, now_date, sizeof(now_date)) != 0)
	{
		if (init_logger(NULL) != 0)
		{
			fputs("Critical: Failed to rotate log file at midnight.\n", stderr);
			pthread_mutex_unlock(&g_log_mutex);
			return;
		}
	}

	// 3. 로그 공통 헤더 출력
    // [HH:MM:SS] [LEVEL] [파일명:함수명:라인] 형식
	fprintf(g_log_file, "[%02d:%02d:%02d] [%s] [%s:%s:%d] ",
			tm_info.tm_hour, tm_info.tm_min, tm_info.tm_sec,
			level, file, func, line);

	// 4. 가변 인자(Variadic Arguments) 처리 시작
	va_list args;
	va_start(args, fmt);     			// fmt 이후에 들어온 가변 인자들을 리스트로 관리
	vfprintf(g_log_file, fmt, args); 	// 전달받은 포맷과 인자들을 파일에 기록
	va_end(args);            			// 가변 인자 메모리 정리

	// 5. 줄바꿈 및 데이터 강제 기록
	fprintf(g_log_file, "\n");

	// 버퍼의 내용을 즉시 디스크에 기록 (프로그램 비정상 종료 시 로그 손실 방지)
	fflush(g_log_file);

	// 뮤텍스 잠금 해제
	pthread_mutex_unlock(&g_log_mutex);
}

int init_thread_attr(void)
{
	// 1. 스레드 생성 옵션을 설정하기 위한 속성 객체 초기화
	if (pthread_attr_init(&g_pthread_attr) != 0)
	{
		LOG_ERROR("Failed pthread_attr_init()");
		return -1;
	}

	// 2. 스레드 종료 시 자원이 자동으로 시스템에 반환되도록 분리(Detached) 상태로 설정
	// 이 설정이 완료되면 해당 속성으로 생성된 스레드는 pthread_join()으로 기다릴 수 없음
	if (pthread_attr_setdetachstate(&g_pthread_attr, PTHREAD_CREATE_DETACHED) != 0)
	{
		LOG_ERROR("Failed pthread_attr_setdetachstate()");
		// 설정 실패 시, 이미 초기화된 속성 객체 정리
		pthread_attr_destroy(&g_pthread_attr);
		return -1;
	}

	return 0;
}

int destroy_thread_attr(void)
{
	// 초기화되었던 스레드 속성(Attribute) 객체 파괴 및 자원 반환
	if (pthread_attr_destroy(&g_pthread_attr) != 0)
	{
		LOG_ERROR("Failed pthread_attr_destroy()");
		return -1;
	}

	return 0;
}

int create_thread(pthread_t* out_t_id, void* (*func)(void *), void* arg, pthread_mutex_t* out_mutex, int use_attr)
{
	// 1. 필수 매개변수 유효성 검사
	if (out_t_id == NULL)
	{
		LOG_ERROR("pthread_t pointer is NULL");
		return -1;
	}

	// 2. 뮤텍스 초기화 (스레드 생성보다 먼저 수행)
	// 스레드가 실행되자마자 뮤텍스를 사용할 수 있도록 안전하게 먼저 준비합니다.
	if (out_mutex != NULL && pthread_mutex_init(out_mutex, NULL) != 0)
	{
		LOG_ERROR("Failed pthread_mutex_init()");
		return -1;
	}

	// 3. 스레드 생성
	// 준비된 뮤텍스와 인자(arg)를 가지고 스레드를 시작합니다.
	int result = 0;
	if (use_attr == 1)
		result = pthread_create(out_t_id, &g_pthread_attr, func, arg);
	else
		result = pthread_create(out_t_id, NULL, func, arg);

	if (result != 0)
	{
		LOG_ERROR("Failed pthread_create()");
		// 스레드 생성에 실패했으므로, 앞서 만든 뮤텍스를 파괴하여 자원 누수를 방지합니다.
		if (out_mutex != NULL)
		{
			pthread_mutex_destroy(out_mutex);
		}
		return -1;
	}

	return 0;
}

/**
 * @brief 커넥션 풀에서 detached 상태로 스레드를 생성하는 유틸리티 함수
 *  ( detached 스레드는 종료 시 자동으로 자원을 해제하므로, join이 필요 없습니다. )
 * @param start_routine 스레드에서 실행할 함수 포인터
 * @param arg start_routine에 전달할 인자 포인터
 * @return 0이면 성공, 그 외는 에러 코드
 */
int create_detached_thread_db(void *(*start_routine)(void *), void *arg)
{
    
    pthread_t tid;
    pthread_attr_t attr;

    // 속성 초기화
    if (pthread_attr_init(&attr) != 0)
    {
        return -1; // 실패
    }

    // detached 상태로 설정
    if (pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED) != 0)
    {
        pthread_attr_destroy(&attr);
        return -1;
    }

    // 스레드 생성
    int ret = pthread_create(&tid, &attr, start_routine, arg);

    // 속성 해제
    pthread_attr_destroy(&attr);

    return ret; // 0이면 성공, 그 외는 에러 코드
}

unsigned int get_hash_index(const char* str, unsigned int table_size)
{
	if (table_size == 0)
	{
		LOG_ERROR("Invalide argument table_size is 0");
		return 0;
	}

	if (str == NULL)
	{
		LOG_ERROR("Invalide argument str is NULL");
		return 0;
	}
	

	unsigned int hash = 5381;
	const unsigned char* temp = (const unsigned char*)str;

	while (*temp)
	{
        hash = ((hash << 5) + hash) + *temp++; 
    }


    return (unsigned int)(hash % table_size);
}
