#include "packet_extractor.h"
#include "packet_queue_manager.h"

atomic_int g_total_packets = 0;
atomic_int g_dropped_packets = 0;

void packet_handler_callback(unsigned char* user, const struct pcap_pkthdr* header, const unsigned char* data)
{
    atomic_fetch_add(&g_total_packets, 1);
    // 1. 캡처된 패킷을 분석 스레드들이 공유하는 메인 큐에 삽입
    // 이 과정에서 데이터 복사가 일어나며, 수집 스레드는 즉시 다음 패킷을 잡으러 복귀함
    if (enqueue(header, data) != 0)
    {
        // 큐가 가득 찬 경우(Overflow): 분석 속도가 수집 속도를 못 따라가는 상태
        // 시스템 전체 안정성을 위해 현재 패킷은 드랍(Drop) 처리
        atomic_fetch_add(&g_dropped_packets, 1);
        return;
    }
}

void* packet_extract(void* arg)
{
    pcap_t* handle = (pcap_t*)arg;
    if (handle == NULL)
	{
		LOG_ERROR("pcap handle is NULL in packet_extract thread");
        return NULL;
	}

	/**
     * pcap_loop: 패킷 캡처 엔진의 핵심 루프
     * - 두 번째 인자 '0': 에러가 발생하거나 breakloop가 호출될 때까지 무한 반복
     * - packet_handler_callback: 패킷이 들어올 때 실행될 함수
     */
    int result = pcap_loop(handle, 0, packet_handler_callback, NULL);

	// pcap_breakloop() 호출에 의해 정상 종료된 경우
    if (result == -2)
    {
		LOG_INFO("pcap_loop successfully interrupted by pcap_breakloop.");
    }
	// 루프 실행 중 에러 발생 시
    else if (result < 0)
    {
        LOG_ERROR("An error occurred during pcap_loop");
    }

    pcap_close(handle);
    return NULL;
}