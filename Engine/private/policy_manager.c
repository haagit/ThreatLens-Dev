#include "policy_manager.h"
#include "db_manager.h"

static _Atomic(PolicyData*) g_current_policy = NULL;

int init_policy_manager(void)
{
    if (g_current_policy != NULL)
    {
        LOG_ERROR("Manager is already initialized");
        return -1;
    }

    PolicyData* policy = NULL;
    if (get_policy(&policy) != 0)
    {
        LOG_ERROR("Failed get_policy()");
        return -1;
    }
    atomic_store(&g_current_policy, policy);

    LOG_INFO("Policy manager initialized successfully");
    return 0;
}

void close_policy_manager(void)
{
    while (atomic_load(&g_current_policy->ref_cnt) > 0)
    {
        usleep(10000);
    }
    free_policy(atomic_load(&g_current_policy));
    atomic_store(&g_current_policy, NULL);
    LOG_INFO("Policy manager closed successfully.");
}

int update_policy(void)
{
    PolicyData* new_policy = NULL;

    if (get_policy(&new_policy) != 0)
    {
        LOG_ERROR("Failed get_policy()");
        return -1;
    }
    
    PolicyData* old_policy = atomic_exchange(&g_current_policy, new_policy);

    if (old_policy != NULL)
    {
        // 기존 정책을 사용 중인 스레드들이 작업을 마칠 때까지 대기
        while (atomic_load(&old_policy->ref_cnt) > 0)
        {
            usleep(10000);
        }

        // 메모리 해제
        free_policy(old_policy);
    }

    return 0;
}

POLICYRESULT observe_policy(ParseMeta* p_meta)
{
    if (p_meta == NULL || atomic_load(&g_current_policy) == NULL)
    {
        LOG_ERROR("Critical: Context or Policy Engine is NULL");
        return POLICY_END;
    }

    if (p_meta->domain == NULL)
    {
        LOG_ERROR("Domain field is missing in packet metadata");
        return POLICY_END;
    }

    // TODO : 나중에 실제 프로그램 실행시 무조건 지울 것
    // 테스트를 위해서 사용된 부분임
    // return POLICY_BLOCK;
    
    PolicyData* p_data = NULL;
    while (1)
    {
        p_data = atomic_load(&g_current_policy);
        if (p_data == NULL)
            continue;
        
        atomic_fetch_add(&p_data->ref_cnt, 1);

        if (p_data == atomic_load(&g_current_policy))
            break;
        
        atomic_fetch_sub(&p_data->ref_cnt, 1);
    }

    POLICYRESULT result = POLICY_UNKNOWN;

    time_t now = get_now();
    struct tm tm_info;
	localtime_r(&now, &tm_info);

    result = find_node(p_data, p_meta, &tm_info, FLAG_WHITE);
    if (result != POLICY_UNKNOWN)
    {
        atomic_fetch_sub(&p_data->ref_cnt, 1);
        return result;
    }

    result = find_node(p_data, p_meta, &tm_info, FLAG_BLACK);
    if (result != POLICY_UNKNOWN)
    {
        atomic_fetch_sub(&p_data->ref_cnt, 1);
        return result;
    }

    result = check_regex(p_data, p_meta, &tm_info);
    if (result != POLICY_UNKNOWN)
    {
        atomic_fetch_sub(&p_data->ref_cnt, 1);
        return result;
    }

    // 화이트리스트, 블랙리스트, 정규표현식 다 통과 하면 POLICY_UNKNOWN 반환
    atomic_fetch_sub(&p_data->ref_cnt, 1);
    return POLICY_UNKNOWN;
}

int get_policy(PolicyData** out_data)
{
    if (out_data == NULL || *out_data != NULL)
    {
        LOG_ERROR("Invalid argument: out_data is NULL");
        return -1;
    }

    // 1. 사용할 새 정책 할당
    PolicyData* new_policy = (PolicyData*)calloc(1, sizeof(PolicyData));
    if (new_policy == NULL)
    {
        LOG_ERROR("Failed to allocate memory for new_policy (calloc)");
        return -1;
    }

    atomic_init(&new_policy->ref_cnt, 0);

    // 2. DB 연결해서 정책 불러오기
    MYSQL* conn = get_connection(g_pool);
    if (!conn) {
        LOG_ERROR("get_connection() failed");
        return -1;
    }

    // 타임존 리스트 불러오기
    if (init_timezone(new_policy, conn) == -1)
    {
        LOG_ERROR("init_timezone() failed");
        return -1;
    }

    // 화이트 리스트 불러오기
    if (init_whitelist(new_policy, conn) == -1)
    {
        LOG_ERROR("init_whitelist() failed");
        return -1;
    }

    // 블랙 리스트 도메인 불러오기
    if (init_blacklist_domain(new_policy, conn) == -1)
    {
        LOG_ERROR("init_blacklist_domain() failed");
        return -1;
    }

    release_connection(g_pool, conn);

    *out_data = new_policy;

    return 0;
}

int init_timezone(PolicyData *p_data, MYSQL *conn)
{
    if (p_data == NULL || conn == NULL)
    {
        LOG_ERROR("Invalid values, p_data (%p), conn (%p)", p_data, conn);
        return -1;
    }

    TableAccessTimePolicy* arr_timezone = NULL;
    MYSQL_FIELD* fields = NULL;
    int col_count = 0;

    int count = select_all_access_time_policies(conn, &arr_timezone, &fields, &col_count);
    if (count < 0 || arr_timezone == NULL)
    {
        LOG_ERROR("select_all_access_time_policies() failed");
        return -1;
    }

    if (count == 0)
        return 0;

    TimeZone* new_tz = (TimeZone*)calloc((size_t)count, sizeof(TimeZone));
    if (new_tz == NULL)
    {
        LOG_ERROR("new_tz calloc() failed");
        return -1;
    }
    p_data->timezone_start_pointer = new_tz;

    for (int i = 0; i < count; i++)
    {
        TimeZone* tz = &new_tz[i];
        TableAccessTimePolicy* policy = &arr_timezone[i];
        memcpy(tz->timezone_id, policy->time_zone_id, sizeof(tz->timezone_id));
        tz->days_of_week = policy->days_of_week;

        const char* start_time = policy->start_time;
        const char* end_time = policy->end_time;
        tz->start_time = (start_time[0] - 48) * 1000 + (start_time[1] - 48) * 100 + (start_time[3] - 48) * 10 + (start_time[4] - 48);
        tz->end_time = (end_time[0] - 48) * 1000 + (end_time[1] - 48) * 100 + (end_time[3] - 48) * 10 + (end_time[4] - 48);
    }

    p_data->timezone_list = new_tz;
    p_data->timezone_cnt = count;

    return 0;
}

int init_whitelist(PolicyData* p_data, MYSQL* conn)
{
    if (p_data == NULL || conn == NULL)
    {
        LOG_ERROR("Invalid values, p_data (%p), conn (%p)", p_data, conn);
        return -1;
    }

    TableWhiteListPolicy* arr_whitelist = NULL;
    MYSQL_FIELD* fields = NULL;
    int col_count = 0;

    int count = select_table_white_list_policies_apply(conn, 1, &arr_whitelist, &fields, &col_count);
    if (count < 0 || arr_whitelist == NULL)
    {
        LOG_ERROR("select_table_white_list_policies_apply() failed");
        return -1;
    }

    if (count == 0)
        return 0;

    PolicyNode* new_node = (PolicyNode*)calloc((size_t)count, sizeof(PolicyNode));
    if (new_node == NULL)
    {
        LOG_ERROR("new_node calloc() failed");
        return -1;
    }
    p_data->white_start_pointer = new_node;

    for (int i = 0; i < count; i++)
    {
        PolicyNode* node = &new_node[i];
        TableWhiteListPolicy* policy = &arr_whitelist[i];
        size_t domain_len = strlen(policy->domain);
        node->domain = (char*)calloc(1, domain_len + 1);
        if (node->domain == NULL)
        {
            LOG_ERROR("node->domain calloc() failed, current i: [%d]", i);
            return -1;
        }
        memcpy(node->domain, policy->domain, domain_len);
        memcpy(node->Node_ID, policy->policy_id, sizeof(node->Node_ID));
        node->action = POLICY_SAFE;
        node->schedule_idx = -1;

        int hash_index = get_hash_index(policy->domain, (unsigned int)POLICY_TABLE_SIZE);
        PolicyNode* p_node_top = p_data->white_domain_list[hash_index];
        if (p_node_top == NULL)
            p_data->white_domain_list[hash_index] = node;
        else
        {
            if (link_node(p_node_top, node) == -1)
            {
                LOG_ERROR("link_node() failed, current i: [%d]]", i);
                return -1;
            }
        }
        
        clear_struct_white_list_policies(policy);
    }

    return 0;
}

int init_blacklist_domain(PolicyData* p_data, MYSQL* conn)
{
    if (p_data == NULL || conn == NULL)
    {
        LOG_ERROR("Invalid values, p_data (%p), conn (%p)", p_data, conn);
        return -1;
    }

    TableBlackListPolicy* arr_blacklist = NULL;
    MYSQL_FIELD* fields = NULL;
    int col_count = 0;

    int count = select_table_black_list_policies_domain(conn, 1, NULL, &arr_blacklist, &fields, &col_count);
    if (count < 0 || arr_blacklist == NULL)
    {
        LOG_ERROR("select_table_black_list_policies_domain() failed");
        return -1;
    }

    if (count == 0)
        return 0;

    PolicyNode* new_node = (PolicyNode*)calloc((size_t)count, sizeof(PolicyNode));
    if (new_node == NULL)
    {
        LOG_ERROR("new_node calloc() failed");
        return -1;
    }
    p_data->black_start_pointer = new_node;

    for (int i = 0; i < count; i++)
    {
        PolicyNode* node = &new_node[i];
        TableBlackListPolicy* policy = &arr_blacklist[i];
        size_t domain_len = strlen(policy->domain);
        node->domain = (char*)calloc(1, domain_len + 1);
        if (node->domain == NULL)
        {
            LOG_ERROR("node->domain calloc() failed, current i: [%d]", i);
            return -1;
        }
        memcpy(node->domain, policy->domain, domain_len);
        memcpy(node->Node_ID, policy->policy_id, sizeof(node->Node_ID));
        node->action = policy->danger_level == 1 ? POLICY_WARNING : POLICY_BLOCK;
        node->schedule_idx = -1;
        
        if (policy->time_zone_id != NULL)
        {
            for (int j = 0; j < p_data->timezone_cnt; j++)
            {
                if (strcmp(p_data->timezone_list[j].timezone_id, policy->time_zone_id) == 0)
                {
                    node->schedule_idx = i;
                    break;
                }
            }
        }
        
        int hash_index = get_hash_index(policy->domain, (unsigned int)POLICY_TABLE_SIZE);
        PolicyNode* p_node_top = p_data->black_domain_list[hash_index];
        if (p_node_top == NULL)
            p_data->black_domain_list[hash_index] = node;
        else
        {
            if (link_node(p_node_top, node) == -1)
            {
                LOG_ERROR("link_node() failed, current i: [%d]]", i);
                return -1;
            }
        }
        
        clear_struct_black_list_policy(policy);
    }

    return 0;
}

int init_blacklist_regex(PolicyData* p_data, MYSQL* conn)
{
    if (p_data == NULL || conn == NULL)
    {
        LOG_ERROR("Invalid values, p_data (%p), conn (%p)", p_data, conn);
        return -1;
    }

    TableBlackListPolicy* arr_regex = NULL;
    MYSQL_FIELD* fields = NULL;
    int col_count = 0;

    int count = select_table_black_list_policies_regex_pattern(conn, 1, NULL, &arr_regex, &fields, &col_count);
    if (count < 0 || arr_regex == NULL)
    {
        LOG_ERROR("select_table_black_list_policies_regex_pattern() failed");
        return -1;
    }

    if (count == 0)
        return 0;
    
    RegexNode* new_node = (RegexNode*)calloc((size_t)count, sizeof(RegexNode));
    if (new_node == NULL)
    {
        LOG_ERROR("new_node calloc() failed");
        return -1;
    }
    p_data->regex_start_pointer = new_node;

    for (int i = 0; i < count; i++)
    {
        RegexNode* node = &new_node[i];
        TableBlackListPolicy* policy = &arr_regex[i];
        size_t regex_len = strlen(policy->regex_pattern);
        node->pattern_str = (char*)calloc(1, regex_len + 1);
        if (node->pattern_str == NULL)
        {
            LOG_ERROR("node->pattern_str calloc() failed, current i: [%d]", i);
            return -1;
        }

        char errbuf[1024] = {0};
        int result = regcomp(&node->regex, node->pattern_str, REG_EXTENDED | REG_ICASE | REG_NOSUB);
        if (result)
        {
            regerror(result, &node->regex, node->pattern_str, sizeof(errbuf));
            LOG_ERROR("regcomp() failed, [%s]", errbuf);
            return -1;
        }

        memcpy(node->pattern_str, policy->regex_pattern, regex_len);
        memcpy(node->Node_ID, policy->policy_id, sizeof(node->Node_ID));
        node->action = policy->danger_level == 1 ? POLICY_WARNING : POLICY_BLOCK;
        node->schedule_idx = -1;
        
        if (policy->time_zone_id != NULL)
        {
            for (int j = 0; j < p_data->timezone_cnt; j++)
            {
                if (strcmp(p_data->timezone_list[j].timezone_id, policy->time_zone_id) == 0)
                {
                    node->schedule_idx = i;
                    break;
                }
            }
        }
        
        RegexNode* r_node_top = p_data->regex_list;
        if (r_node_top == NULL)
            p_data->regex_list = node;
        else
        {
            if (link_regex_node(r_node_top, node) == -1)
            {
                LOG_ERROR("link_regex_node() failed, current i: [%d]]", i);
                return -1;
            }
        }

        clear_struct_black_list_policy(policy);
    }

    return 0;
}

int is_in_timezone(PolicyData* p_data, int index, struct tm* tm_info)
{
    // 스케줄 미지정 시 항상 참
    if (index < 0)
        return 1;

    TimeZone* tz = (p_data->timezone_list + index);
    if (tz == NULL)
    {
        LOG_ERROR("timezone is NULL, index is %d", index);
        return -1;
    }

    DATE today = (DATE)(1 << tm_info->tm_wday);
    if (tz->days_of_week & (char)today)
    {
        int now_time = tm_info->tm_hour * 100 + tm_info->tm_min;

        if (tz->start_time < tz->end_time)
        {
            if (tz->start_time <= now_time && now_time <= tz->end_time)
                return 1;
        }
        else
        {
            if (tz->start_time <= now_time || now_time <= tz->end_time)
                return 1;
        }
        
        return 0;
    }

    return 0;
}

POLICYRESULT find_node(PolicyData* p_data, ParseMeta* p_meta, struct tm* tm_info, int flag)
{
    if (p_data == NULL || p_meta == NULL || tm_info == NULL)
    {
        LOG_ERROR("find_node: NULL argument detected. (p_data:%p, p_meta:%p, tm_info:%p, flag:%d)", 
           p_data, p_meta, tm_info, flag);
        return POLICY_END;
    }

    const char* domain = p_meta->domain;
    unsigned int index = get_hash_index(domain, POLICY_TABLE_SIZE);
    const PolicyNode* current = NULL;
    if (flag == FLAG_WHITE)
        current = p_data->white_domain_list[index];
    else if (flag == FLAG_BLACK)
        current = p_data->black_domain_list[index];
    else
    {
        LOG_ERROR("Invalid flag: %d", flag);
        return POLICY_END;
    }

    while (current != NULL)
    {
        if (strcmp(current->domain, domain) == 0)
        {
            p_meta->matched_type = (uint8_t)flag;
            memcpy(p_meta->policy_id, current->Node_ID, sizeof(p_meta->policy_id));
            int tz_result = is_in_timezone(p_data, current->schedule_idx, tm_info);
            if (tz_result == 1)
                return current->action;
            else if (tz_result == -1)
            {
                LOG_ERROR("Timezone check failed (Error -1) for domain: %s", domain);
                return POLICY_BLOCK;
            }
            else
                return (current->action == POLICY_SAFE) ? POLICY_BLOCK : POLICY_SAFE;
        }
        current = current->next;
    }

    return POLICY_UNKNOWN;
}

POLICYRESULT check_regex(PolicyData* p_data, ParseMeta* p_meta, struct tm* tm_info)
{
    if (p_data == NULL || p_meta == NULL || tm_info == NULL)
    {
        LOG_ERROR("check_regex: NULL argument detected. (p_data:%p, p_meta:%p, tm_info:%p)", 
           p_data, p_meta, tm_info);
        return POLICY_END;
    }

    const char* domain = p_meta->domain;
    const RegexNode* current = p_data->regex_list;

    while (current != NULL)
    {
        if (regexec(&current->regex, domain, 0, NULL, 0) == 0)
        {
            p_meta->matched_type = (uint8_t)FLAG_BLACK;
            memcpy(p_meta->policy_id, current->Node_ID, sizeof(p_meta->policy_id));
            int tz_result = is_in_timezone(p_data, current->schedule_idx, tm_info);
            if (tz_result == 1)
                return current->action;
            else if (tz_result == -1)
            {
                LOG_ERROR("Timezone check failed (Error -1) for domain: %s", domain);
                return POLICY_BLOCK;
            }
            else
                return (current->action == POLICY_SAFE) ? POLICY_BLOCK : POLICY_SAFE;
        }

        current = current->next;
    }

    return POLICY_UNKNOWN;
}

int link_node(PolicyNode* p_node, PolicyNode* p_new_node)
{
    if (p_node == NULL || p_new_node == NULL)
    {
        LOG_ERROR("Invalid argument p_node (%p), p_new_node (%p)", p_node, p_new_node);
        return -1;
    }

    PolicyNode* last_node = p_node;
    while (last_node->next != NULL)
        last_node = last_node->next;
    
    last_node->next = p_new_node;

    return 0;
}

int link_regex_node(RegexNode* r_node, RegexNode* r_new_node)
{
    if (r_node == NULL || r_new_node == NULL)
    {
        LOG_ERROR("Invalid argument r_node (%p), r_new_node (%p)", r_node, r_new_node);
        return -1;
    }

    RegexNode* last_node = r_node;
    while (last_node->next != NULL)
        last_node = last_node->next;
    
    last_node->next = r_new_node;

    return 0;
}

void free_policy_node(PolicyNode* p_node)
{
    if (p_node == NULL)
        return;

    PolicyNode* current = p_node;
    while (current != NULL)
    {
        free(current->domain);
        current->domain = NULL;
        current = current->next;
    }
}

void free_regex_node(RegexNode* regex_node)
{
    if (regex_node == NULL)
        return;
    
    RegexNode* current = regex_node;
    while (current != NULL)
    {
        free(current->pattern_str);
        current->pattern_str = NULL;
        regfree(&current->regex);
        current = current->next;
    }
}

void free_policy(PolicyData* p_data)
{
    if (p_data == NULL)
        return;

    // 1. 도메인 해시 테이블(화이트/블랙) 내의 모든 연결 리스트 해제
    for (int i = 0; i < POLICY_TABLE_SIZE; i++)
    {
        free_policy_node(p_data->white_domain_list[i]);
        free_policy_node(p_data->black_domain_list[i]);
    }
    free(p_data->white_start_pointer);
    p_data->white_start_pointer = NULL;
    free(p_data->black_start_pointer);
    p_data->black_start_pointer = NULL;

    // 2. 타임존 정보 리스트 해제
    free(p_data->timezone_start_pointer);
    p_data->timezone_start_pointer = NULL;

    // 3. 정규표현식 연결 리스트 해제
    free_regex_node(p_data->regex_list);
    free(p_data->regex_start_pointer);
    p_data->regex_start_pointer = NULL;

    // 4. 최상위 구조체 자체 해제
    free(p_data);
}
