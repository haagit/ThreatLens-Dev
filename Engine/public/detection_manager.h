#pragma once
#include "engine_define.h"


/**
 * @brief 하위 모듈 초기화 및 관리, 메인에서 스레드 생성 전 호출
 * @return int 0: 성공, -1: 실패 (실패 시 상세 로그 기록)
 */
int init_detection_manager(int detection_thread_num);

/**
 * @brief 탐지스레드 하위 모듈 할당해제, 프로그램 종료 전 메인에서 호출
 */
int free_detection_manager(void);

void* detection_worker(void* arg);

int run_detection_manager(atomic_int* run_status);