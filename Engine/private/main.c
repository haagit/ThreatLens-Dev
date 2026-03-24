#include <signal.h>
#include "main.h"
#include "packet_manager.h"
#include "detection_manager.h"
#include "packet_queue_manager.h"
#include "policy_manager.h"
#include "log_manager.h"
#include "db_connector.h"

static atomic_int g_keep_running;

int main(void)
{
	signal(SIGINT, handle_signal);
	signal(SIGPIPE, SIG_IGN);
	signal(SIGTERM, handle_signal);

	if (init_main() != 0)
	{
		fputs("Failed init_main()", stderr);
		close_main();
		return -1;
	}
	
	loop_main();

	close_main();
	return 0;
}

int init_main(void)
{
	// 1. init logger
	if (init_logger("./logs") != 0)
	{
		fputs("Failed init_logger()\n", stderr);
		return -1;
	}

	// 2. 스레드 생성하기전 속성 초기화
	if (init_thread_attr() != 0)
	{
	 	LOG_ERROR("Failed init_thread_attr()");
		return -1;
	}

	// 3. init db manager
    g_pool = init_pool("localhost", "ktech", "ktech!@#$", "threatlens", 3306, 5, 2);
    if (!g_pool) {
		LOG_ERROR("DB pool 초기화에 실패 하여 프로그램을 종료합니다.");
		return -1;
	}

	// 4. init policy manager
	if (init_policy_manager() != 0)
	{
		LOG_ERROR("Failed init_policy_manager()");
		return -1;
	}

	// 5. init packet manager
	if (init_packet_manager() != 0)
	{
		LOG_ERROR("Failed init_packet_manager()");
		return -1;
	}

	// 7. init detection manager
	if (init_detection_manager(DETECTION_THREAD_SIZE) != 0)
	{
		LOG_ERROR("Failed init_detection_manager()");
		return -1;
	}

	// 8. init packet queue manager
	if (init_queue_manager(DETECTION_THREAD_SIZE) != 0)
	{
		LOG_ERROR("Failed init_queue_manager()");
		return -1;
	}

	// 9. init log manager
	if (init_log_manager() != 0)
	{
		LOG_ERROR("Failed init_log_manager()");
		return -1;
	}

	// 10. init django manager


	atomic_store(&g_keep_running, 1);
	LOG_INFO("main initialized successfully.");
    return 0;
}


int loop_main(void)
{
	run_log_manager(&g_keep_running);
	run_packet_manager();
	run_detection_manager(&g_keep_running);

	// 신호 파일 경로 정의
    const char* reload_file = "/tmp/threatlens.reload";
    int check_counter = 0;
	
	LOG_INFO("loop_main while start");
	while (atomic_load(&g_keep_running))
	{
		update_time();
		
		// TODO : 일정 시간마다 체크해야할 것들 호출
		if (++check_counter >= 50) // 0.5초 단위
        {
            check_counter = 0; // 카운터 초기화

            // 파일이 존재(F_OK)하는지 확인
            if (access(reload_file, F_OK) == 0) 
            {
                // LOG_INFO("Policy update signal detected from Django.");

                // 중복 실행 방지 파일 먼저 삭제 (unlink)
                if (unlink(reload_file) == 0) 
                {
                    if (update_policy() != 0) 
					{
                        LOG_ERROR("Failed to update policy from Database.");
                    }
                }
                else 
				{
                    // (EACCES: 권한 거부)
    				LOG_ERROR("Failed to delete reload file. Error: %s", strerror(errno));
                }
            }
        }

		usleep(10000);
	}

	return 0;
}

void close_main(void)
{
	// TODO : 추가되는 매니저도 여기서 다 close할 것

	// close packet manager
	close_packet_manager();

	// TODO: close detection manager
	free_detection_manager();

	// close queue manager
	close_queue_manager();

	// close log manager
	close_log_manager();
	usleep(1000000);

	// TODO : close db manager
	destroy_pool(g_pool);

	// close policy manager
	close_policy_manager();

	// TODO : close django manager

	destroy_thread_attr();

	// 가장 마지막에 close_logger() 호출
	LOG_INFO("main closed successfully.");
	close_logger();

}

void handle_signal(int sig)
{
	atomic_store(&g_keep_running, 0);
}
