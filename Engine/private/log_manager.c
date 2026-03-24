#include "log_manager.h"
#include "db_manager.h"

static LogQueue* g_log_queue = NULL;
static pthread_t log_thread;

int init_log_manager(void)
{
    if (g_log_queue != NULL)
    {
        LOG_ERROR("Manager is already initialized");
        return -1;
    }

    g_log_queue = (LogQueue*)calloc(1, sizeof(LogQueue));
    if (g_log_queue == NULL)
    {
        LOG_ERROR("Failed to allocate memory for g_log_queue (calloc)");
        return -1;
    }

    if (pthread_mutex_init(&(g_log_queue->lock), NULL) != 0)
    {
        LOG_ERROR("Failed pthread_mutex_init()");
        free(g_log_queue);
        g_log_queue = NULL;
        return -1;
    }

    if (pthread_cond_init(&(g_log_queue->cond_data_available), NULL) != 0)
    {
        LOG_ERROR("Failed pthread_cond_init()");
        pthread_mutex_destroy(&(g_log_queue->lock));
        free(g_log_queue);
        g_log_queue = NULL;
        return -1;
    }

    LOG_INFO("Log manager initialized (Size: %zu MB)", sizeof(LogQueue) / (1024 * 1024));

    return 0;
}

int run_log_manager(atomic_int* run_status)
{
    if (run_status == NULL)
    {
        LOG_ERROR("Invalid argument");
        return -1;
    }
    LogThreadArg* arg = (LogThreadArg*)malloc(sizeof(LogThreadArg));
    arg->main_run_status = run_status;
    if (create_thread(&log_thread, log_recording, (void*)(arg), NULL, 1) != 0)
    {
        LOG_ERROR("Failed to create log recording thread.");
        free(arg);
        return -1;
    }

    LOG_INFO("log manager thread started successfully.");
    return 0;
}

void close_log_manager(void)
{
    if (g_log_queue == NULL)
        return;

    pthread_cond_broadcast(&g_log_queue->cond_data_available);

    LOG_INFO("Log manager closed successfully.");
}

int push_log(ParseMeta* p_meta)
{
    if (g_log_queue == NULL || p_meta == NULL)
    {
        LOG_ERROR("push_log: NULL argument detected. (g_log_queue:%p, p_meta:%p)", g_log_queue, p_meta);
        return -1;
    }

    // 1. 큐가 가득 찼는지 확인
    int next_rear = (g_log_queue->rear + 1) % MAX_LOG_SLOT_SIZE;
    if (next_rear == g_log_queue->front)
    {
        // 가득차면 버리기
        LOG_WARN("Log queue is full, dropping log");
        return 1;
    }

    pthread_mutex_lock(&g_log_queue->lock);

    // 2. 데이터 복사
    memcpy(&g_log_queue->log_list[g_log_queue->rear], p_meta, sizeof(ParseMeta));

    // 3. 인덱스 업데이트
    g_log_queue->rear = next_rear;

    // 4. 로그 매니저에게 데이터가 왔음을 알림
    pthread_cond_signal(&g_log_queue->cond_data_available);

    pthread_mutex_unlock(&g_log_queue->lock);

    return 0;
}

int pop_log(ParseMeta* out_meta, atomic_int* run_status, MYSQL** conn)
{
    if (g_log_queue == NULL || out_meta == NULL || run_status == NULL)
    {
        LOG_ERROR("pop_log: NULL argument detected. (g_log_queue:%p, p_meta:%p, run_status:%p)", g_log_queue, out_meta, run_status);
        return -1;
    }

    pthread_mutex_lock(&g_log_queue->lock);

    // 1. 큐가 비어있는지 확인 (front == rear 면 빈 상태)
    while (g_log_queue->front == g_log_queue->rear)
    {
        if (*conn != NULL)
        {
            release_connection(g_pool, *conn);
            *conn = NULL;
        }
        if (atomic_load(run_status) == 0)
        {
            pthread_mutex_unlock(&g_log_queue->lock);
            release_connection(g_pool, *conn);
            *conn = NULL;
            return 1;
        }
        pthread_cond_wait(&g_log_queue->cond_data_available, &g_log_queue->lock);
    }

    if (*conn == NULL)
        *conn = get_connection(g_pool);

    // 2. 현재 front 위치에서 데이터 복사
    int current_front = g_log_queue->front;
    memcpy(out_meta, &g_log_queue->log_list[current_front], sizeof(ParseMeta));

    // 3. front 인덱스 업데이트
    g_log_queue->front = (current_front + 1) % MAX_LOG_SLOT_SIZE;;

    pthread_mutex_unlock(&g_log_queue->lock);

    return 0;
}

void* log_recording(void* arg)
{
    LogThreadArg* argument = (LogThreadArg*)arg;
    if (argument == NULL)
    {
        LOG_ERROR("arg is NULL in log_recording thread");
        return NULL;
    }

    ParseMeta meta = {0};
    int result = 0;
    MYSQL* conn = NULL;

    while (1)
    {
        result = pop_log(&meta, argument->main_run_status, &conn);
        if (result == -1)
        {
            LOG_ERROR("System Error in pop_log");
            break;
        }
        if (result == 1)
        {
            LOG_INFO("Log queue is empty and exit signal received. Exiting thread.");
            break;
        }
        if (conn == NULL)
        {
            LOG_ERROR("conn is NULL");
            break;
        }

        if (meta.matched_type == 3)
        {
            result = insert_normal_packet_detection_log(conn, meta.src_ip, meta.dst_ip, meta.src_port, meta.dst_port, meta.protocol, meta.ttl, meta.matched_type,
                                                        NULL, meta.action_taken, meta.ai_version, &meta.ai_score, &meta.threshold, meta.domain, meta.request_url,
                                                        meta.src_mac, meta.dst_mac, meta.description[0] == '\0' ? NULL : meta.description);
        }
        else
        {
            result = insert_normal_packet_detection_log(conn, meta.src_ip, meta.dst_ip, meta.src_port, meta.dst_port, meta.protocol, meta.ttl, meta.matched_type,
                                                        meta.policy_id, meta.action_taken, NULL, NULL, NULL, meta.domain, meta.request_url,
                                                        meta.src_mac, meta.dst_mac, meta.description[0] == '\0' ? NULL : meta.description);
        }

        // if (result == false)
        // {
        //     LOG_ERROR("insert_normal_packet_detection_log() failed");
        //     break;
        // }
    }

    free(argument);
    pthread_cond_destroy(&g_log_queue->cond_data_available);
    pthread_mutex_destroy(&g_log_queue->lock);
    free(g_log_queue);
    g_log_queue = NULL;
    return NULL;
}
