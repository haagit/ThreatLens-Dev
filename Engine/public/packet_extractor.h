#pragma once
#include "engine_define.h"

// --------------- packet_manager가 호출하는 함수 --------------- //
/**
 * @brief libpcap에서 패킷을 캡처할 때마다 호출되는 콜백 함수
 * @param user   pcap_loop에서 넘겨준 사용자 정의 인자 (현재 NULL)
 * @param header 패킷 캡처 메타데이터 (시간, 캡처된 길이 등)
 * @param data   실제 패킷 데이터 바이트 배열
 */
void packet_handler_callback(unsigned char* user, const struct pcap_pkthdr* header, const unsigned char* data);

/**
 * @brief 패킷 수집 전 전담 스레드 함수
 * @param arg EngineContext로부터 전달받은 pcap_t 핸들
 */
void* packet_extract(void* arg);
// ============================================================== //