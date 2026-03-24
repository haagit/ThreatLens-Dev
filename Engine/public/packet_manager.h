#pragma once
#include "engine_define.h"

// --------------- main에서 호출하는 함수 --------------- //
/**
 * @brief 네트워크 인터페이스(eno4)를 오픈하고 패킷 캡처 환경을 초기화함
 * @return int 0: 성공, -1: 실패 (pcap 핸들 생성 또는 활성화 실패)
 */
int init_packet_manager(void);

/**
 * @brief 패킷 수집 스레드를 생성하고 실제로 캡처 루프를 시작함
 * @return int 0: 성공, -1: 실패
 */
int run_packet_manager(void);

/**
 * @brief 패킷 캡처를 중단하고 할당된 모든 자원을 해제함
 */
void close_packet_manager(void);
// ====================================================== //