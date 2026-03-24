#include "packet_manager.h"
#include "packet_extractor.h"

static pcap_t* handle = NULL;
static pthread_t packet_thread;

int init_packet_manager(void)
{
    char errbuf[PCAP_ERRBUF_SIZE] = {0};
    const char* dev = "eno1";

    // 2. 패킷 캡처 핸들 생성 (pcap_create)
    // 메모리가 할당되지만, pcap_activate 전까지는 실제 인터페이스가 열리지는 않음
    handle = pcap_create(dev, errbuf);
    if (handle == NULL)
    {
        LOG_ERROR(errbuf);
        return -1;
    }

    // 3. 캡처 옵션 설정
    // Immediate Mode: 패킷이 들어오는 즉시 버퍼링 없이 애플리리케이션에 전달 (실시간성 향상)
    if (pcap_set_immediate_mode(handle, true) != 0)
    {
        LOG_ERROR(pcap_geterr(handle));
    }

    // Timeout: 커널 버퍼에서 패킷을 읽어올 때의 대기 시간 (3ms)
    if (pcap_set_timeout(handle, 1) != 0)
    {
        LOG_ERROR(pcap_geterr(handle));
    }
    
    if (pcap_set_promisc(handle, 1) != 0)
    {
        LOG_ERROR(pcap_geterr(handle));
    }

    // 4. 핸들 활성화 (pcap_activate)
    // 이 시점에 실제 네트워크 인터페이스에 바인딩됨
    if (pcap_activate(handle) != 0)
    {
        LOG_ERROR(pcap_geterr(handle));
        pcap_close(handle);
        return -1;
    }

    // 5. BPF(Berkeley Packet Filter) 설정
    struct bpf_program fp;

    // 컴파일: "tcp dst port 80" 필터 문자열을 기계어로 변환
    if (pcap_compile(handle, &fp, "tcp dst port 80", 1, PCAP_NETMASK_UNKNOWN) != 0)
    {
        LOG_ERROR(pcap_geterr(handle));
        pcap_close(handle);
        return -1;
    }
    
    // 필터 적용: 커널 레벨에서 해당 포트 패킷만 걸러내도록 설정
    if (pcap_setfilter(handle, &fp) != 0)
    {
        LOG_ERROR(pcap_geterr(handle));
        pcap_close(handle);
        pcap_freecode(&fp);
        return -1;
    }

    // 필터 적용 후, 컴파일된 임시 구조체 자원 즉시 해제 (Memory Leak 방지)
    pcap_freecode(&fp);

    LOG_INFO("Packet manager initialized successfully.");
    return 0;
}

int run_packet_manager(void)
{
    // 1. 패킷 추출(수집) 전용 스레드 생성
    if (create_thread(&packet_thread, packet_extract, (void*)(handle), NULL, 1) != 0)
    {
        LOG_ERROR("Failed to create packet capture thread.");
        return -1;
    }

    LOG_INFO("Packet manager thread started successfully.");
    return 0;
}

void close_packet_manager(void)
{
    if (handle == NULL) return;

    pcap_breakloop(handle);
    handle = NULL;
    
    LOG_INFO("Packet manager closed successfully.");
}