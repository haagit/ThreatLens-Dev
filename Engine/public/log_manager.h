#pragma once
#include "engine_define.h"

typedef struct LogThreadArg
{
    atomic_int* main_run_status;
} LogThreadArg;

// --------------- main에서 호출하는 함수 --------------- //
/**
 * @brief 로그 매니저를 초기화하고 공유 큐 메모리를 할당합니다.
 * @return 성공 시 0, 실패 시 -1
 */
int init_log_manager(void);

/**
 * @brief 로그 기록을 위한 백그라운드 스레드를 생성하고 구동합니다.
 * @param run_status 메인 스레드에서 관리하는 종료 플래그 (atomic_int)
 * @return 성공 시 0, 실패 시 -1
 */
int run_log_manager(atomic_int* run_status);

/**
 * @brief 로그 매니저 스레드를 안전하게 종료시키고 모든 할당 자원을 해제합니다.
 */
void close_log_manager(void);
// ====================================================== //

// --------------- 제공하는 함수 --------------- //
/**
 * @brief 큐에 새로운 로그 데이터를 삽입합니다.
 * @details 큐가 가득 찼을 경우 해당 로그는 Drop 됩니다.
 * @param p_meta 분석된 패킷 메타데이터 포인터
 * @return 성공 시 0, 실패 또는 Drop 시 -1/0
 */
int push_log(ParseMeta* p_meta);
// ============================================= //

// --------------- log manager 내부 함수 --------------- //
/**
 * @brief 큐에서 로그 데이터를 하나 꺼내옵니다.
 * @details 큐가 비어있을 경우 데이터가 들어올 때까지 대기(Condition Wait)합니다.
 * @param out_meta 데이터를 복사받을 목적지 포인터
 * @param run_status 종료 여부를 체크하기 위한 플래그 포인터
 * @return 성공 시 0, 종료 신호 수신 시 1, 에러 시 -1
 */
int pop_log(ParseMeta* out_meta, atomic_int* run_status, MYSQL** conn);

/**
 * @brief 로그 기록 스레드의 메인 루틴.
 * @param arg LogThreadArg 구조체 포인터 (힙 할당)
 * @return 항상 NULL
 */
void* log_recording(void* arg);
// ===================================================== //