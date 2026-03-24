#pragma once
#include "engine_define.h"

/**
 * @brief 패킷 큐 매니저를 초기화하고 필요한 메모리와 뮤텍스를 할당함
 * @param queue_count 생성할 분석 스레드용 큐의 개수
 * @return int 0: 성공, -1: 메모리 부족 또는 초기화 실패
 */
int init_queue_manager(int queue_count);

/**
 * @brief  수집된 패킷을 가장 한가한(부하가 적은) 큐에 할당함
 * @param  header pcap으로부터 받은 패킷 헤더 (길이, 타임스탬프 등)
 * @param  data   실제 패킷 데이터 포인터
 * @return int    성공 시 0, 모든 큐가 포화 상태일 경우 -1
 */
int enqueue(const struct pcap_pkthdr* header, const unsigned char* data);

/**
 * @brief  특정 스레드 전용 큐에서 패킷을 하나 꺼내옴 (Double-Check 최적화 적용)
 * @param  packet_out 패킷 데이터를 복사해 담을 목적지 (Call by Reference)
 * @param  thread_number 호출한 분석 스레드의 고유 번호 (큐 인덱스)
 * @return int 0: 성공, 1: 큐가 비어있음, -1: 인자 오류
 */
int dequeue(CapturedPacket* out_packet, int thread_number);

/**
 * @brief 큐 매니저가 사용하던 모든 자원을 해제하고 종료함
 */
void close_queue_manager(void);