
#include "db_manager.h"

/**
 * @brief 로그를 db에 기록 ( insert문 실행 )
 */
bool insert_normal_packet_detection_log(MYSQL *conn,
                                 const char *src_ip,
                                 const char *dst_ip,
                                 int src_port,
                                 int dst_port,
                                 int protocol,
                                 int ttl,
                                 int matched_type,
                                 const char *policy_id,
                                 int action_taken,
                                 const char *ai_version,
                                 double *ai_score,
                                 double *threshold,
                                 const char *domain,
                                 const char *request_url,
                                 const char *src_mac,
                                 const char *dst_mac,
                                 const char *description) {
    TablePacketDetectionLog log;

    // 구조체 초기화
    if (!init_struct_packet_detection_log(&log,
            src_ip, dst_ip, src_port, dst_port, protocol, ttl, matched_type,
            policy_id, action_taken, ai_version, ai_score, threshold,
            domain, request_url, src_mac, dst_mac, description)) {
        LOG_ERROR("TablePacketDetectionLog 구조체 초기화 실패");
        clear_struct_packet_detection_log(&log);
        return false;
    }

    const char *insert_sql =
        "INSERT INTO packet_detection_logs (src_ip,dst_ip,src_port,dst_port,protocol,ttl,matched_type,"
        "policy_id,action_taken,ai_version,ai_score,threshold,domain,request_url,src_mac,dst_mac,description)"
        "VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)";

    // INSERT 실행
    bool result = insert_table_packet_detection_log(conn, insert_sql, &log);
    if (!result) {
        LOG_ERROR("packet_detection_log 테이블에 INSERT 쿼리 실행 실패");
    }

    // 구조체 내부 메모리 해제
    clear_struct_packet_detection_log(&log);

    return result;
}

/**
 * @brief 화이트 리스트 정책 가져올 쿼리문
 */
int select_table_white_list_policies_apply(MYSQL *conn,
                                     int is_apply,
                                     TableWhiteListPolicy **results,
                                     MYSQL_FIELD **fields_out,
                                     int *col_count_out) {

    TableWhiteListPolicy cond;
    memset(&cond, 0, sizeof(cond));

    if (!set_white_list_policy_is_apply(&cond, is_apply)) {
        LOG_ERROR("white_list_policies 구조체의 is_apply 설정 실패");
        clear_struct_white_list_policies(&cond);
        *results = NULL;
        *fields_out = NULL;
        *col_count_out = 0;
        return -1;
    }

    const char *select_sql =
        "SELECT policy_id, domain FROM white_list_policies WHERE is_apply = ?";

    QueryOptions opts = (QueryOptions){0};
    opts.max_rows = 0;
    opts.where_cols = (char *[]) { "is_apply", NULL };

    // SELECT 실행 (select_table_white_list_policies가 fields와 col_count도 채워주도록 수정 필요)
    int fetched = select_table_white_list_policies(conn, select_sql,
                                                   &cond, results, &opts,
                                                   fields_out, col_count_out);

    if (fetched >= 0) {
        LOG_INFO("white_list_policies 테이블 SELECT 성공: %d건 조회됨", fetched);
    } else {
        LOG_ERROR("white_list_policies 테이블 SELECT 쿼리 실행 실패");
        *results = NULL;
        *fields_out = NULL;
        *col_count_out = 0;
    }

    clear_struct_white_list_policies(&cond);
    return fetched;
}

/**
 * @brief 블랙 리스트 도메인만 있는 정책 가져올 쿼리문
 */
int select_table_black_list_policies_domain(    MYSQL *conn,
                                                int is_apply,
                                                const char *regex_pattern,
                                                TableBlackListPolicy **results,
                                                MYSQL_FIELD **fields_out,
                                                int *col_count_out ) {
    TableBlackListPolicy cond;
    memset(&cond, 0, sizeof(cond));

    // 조건 설정: is_apply와 regex_pattern
    if (!set_black_list_policy_is_apply(&cond, is_apply)) {
        LOG_ERROR("black_list_policies 구조체의 is_apply 설정 실패");
        clear_struct_black_list_policy(&cond);
        *results = NULL;
        *fields_out = NULL;
        *col_count_out = 0;
        return -1;
    }
    if (!set_black_list_policy_regex_pattern(&cond, regex_pattern)) {
        LOG_ERROR("black_list_policies 구조체의 regex_pattern 설정 실패");
        clear_struct_black_list_policy(&cond);
        *results = NULL;
        *fields_out = NULL;
        *col_count_out = 0;
        return -1;
    }

    // 쿼리문 동적 구성
    const char *select_sql = NULL;
    if (regex_pattern == NULL) {
        select_sql =    // 블랙리스트 정책 중 domain만 있는 정책 가져올 쿼리문
            "SELECT policy_id, domain, time_zone_id, danger_level "
            "FROM black_list_policies "
            "WHERE is_apply = ? AND regex_pattern IS NULL";
    } else {
        select_sql =
            "SELECT policy_id, domain, time_zone_id, danger_level "
            "FROM black_list_policies "
            "WHERE is_apply = ? AND regex_pattern = ?";
    }

    // WHERE 조건 지정
    // QueryOptions opts = (QueryOptions){0};
    // opts.max_rows = 10;
    // opts.where_cols = (char *[]) { "is_apply", "regex_pattern", NULL };
    QueryOptions opts = (QueryOptions){0};
    opts.max_rows = 0;
    opts.where_cols = (regex_pattern == NULL)
        ? (char *[]) { "is_apply", "regex_pattern", NULL }
        : (char *[]) { "is_apply", "regex_pattern", NULL };

    // SELECT 실행
    int fetched = select_table_black_list_policies(conn, select_sql,
                                                   &cond, results, &opts,
                                                   fields_out, col_count_out);

    if (fetched >= 0) {
        LOG_INFO("black_list_policies 테이블 SELECT 성공: %d건 조회됨", fetched);

        // // 결과물 로그 출력 (예시)
        // for (int i = 0; i < fetched; i++) {
        //     TableBlackListPolicy *row = &(*results)[i];
        //     LOG_INFO("Row %d: policy_id=%s, domain=%s, time_zone_id=%s, danger_level=%d",
        //              i,
        //              row->policy_id,
        //              row->domain,
        //              row->time_zone_id,
        //              row->danger_level);
        // }
    } else {
        LOG_ERROR("black_list_policies 테이블 SELECT 쿼리 실행 실패");
        *results = NULL;
        *fields_out = NULL;
        *col_count_out = 0;
    }

    clear_struct_black_list_policy(&cond);
    return fetched;
}

/**
 * @brief 블랙 리스트 정규표현식만 있는 정책 가져올 쿼리문
 * 
 * SELECT policy_id, regex_pattern, time_zone_id, danger_level FROM black_list_policies WHERE is_apply = 1 and domain is null;
 */
int select_table_black_list_policies_regex_pattern( MYSQL *conn,
                                                    int is_apply,
                                                    const char *domain,
                                                    TableBlackListPolicy **results,
                                                    MYSQL_FIELD **fields_out,
                                                    int *col_count_out) {
    TableBlackListPolicy cond;
    memset(&cond, 0, sizeof(cond));

    // 조건 설정: is_apply와 regex_pattern
    if (!set_black_list_policy_is_apply(&cond, is_apply)) {
        LOG_ERROR("black_list_policies 구조체의 is_apply 설정 실패");
        clear_struct_black_list_policy(&cond);
        *results = NULL;
        *fields_out = NULL;
        *col_count_out = 0;
        return -1;
    }
    if (!set_black_list_policy_domain(&cond, domain)) {
        LOG_ERROR("black_list_policies 구조체의 domain 설정 실패");
        clear_struct_black_list_policy(&cond);
        *results = NULL;
        *fields_out = NULL;
        *col_count_out = 0;
        return -1;
    }

    // 쿼리문 동적 구성
    const char *select_sql = NULL;
    if (domain == NULL) {   // select * from black_list_policies WHERE is_apply = 1 AND domain IS NULL;
        select_sql =    // 블랙리스트 정책 중 domain만 있는 정책 가져올 쿼리문
            "SELECT policy_id, regex_pattern, time_zone_id, danger_level "
            "FROM black_list_policies "
            "WHERE is_apply = ? AND domain IS NULL";
        LOG_DEBUG( "null 쿼리 : %s\n", select_sql );

    } else {
        select_sql =
            "SELECT policy_id, regex_pattern, time_zone_id, danger_level "
            "FROM black_list_policies "
            "WHERE is_apply = ? AND domain = ?";
        LOG_DEBUG( "? 쿼리 : %s\n", select_sql );
    }

    // WHERE 조건 지정
    // QueryOptions opts = (QueryOptions){0};
    // opts.max_rows = 10;
    // opts.where_cols = (char *[]) { "is_apply", "regex_pattern", NULL };
    QueryOptions opts = (QueryOptions){0};
    opts.max_rows = 0;
    opts.where_cols = (domain == NULL)
        ? (char *[]) { "is_apply", "domain", NULL }
        : (char *[]) { "is_apply", "domain", NULL };

    // SELECT 실행
    int fetched = select_table_black_list_policies(conn, select_sql,
                                                   &cond, results, &opts,
                                                   fields_out, col_count_out);

    if (fetched >= 0)
    {
        LOG_INFO("black_list_policies 테이블 SELECT 성공: %d건 조회됨", fetched);

        // 결과물 로그 출력 (예시)
        // for (int i = 0; i < fetched; i++) {
        //     TableBlackListPolicy *row = &(*results)[i];
        //     LOG_INFO("Row %d: policy_id=%s, domain=%s, time_zone_id=%s, danger_level=%d",
        //              i,
        //              row->policy_id,
        //              row->domain,
        //              row->time_zone_id,
        //              row->danger_level);
        // }
    }
    else
    {
        LOG_ERROR("black_list_policies 테이블 SELECT 쿼리 실행 실패");
        *results = NULL;
        *fields_out = NULL;
        *col_count_out = 0;
    }

    clear_struct_black_list_policy(&cond);
    return fetched;
}

/**
 * @brief 타임존 가져올 쿼리문
 */
int select_all_access_time_policies(MYSQL *conn,
                                    TableAccessTimePolicy **results,
                                    MYSQL_FIELD **fields_out,
                                    int *col_count_out)
{

    TableAccessTimePolicy cond;
    memset(&cond, 0, sizeof(cond));

    // 타임존 가져올 쿼리문
    const char *select_sql =
        "SELECT time_zone_id, utc, start_time, end_time, days_of_week "
        "FROM access_time_policies";

    QueryOptions opts = (QueryOptions){0};
    opts.max_rows = 0;

    // SELECT 실행
    int fetched = select_table_access_time_policies(conn, select_sql,
                                                   &cond, results, &opts,
                                                   fields_out, col_count_out);
    if (fetched >= 0)
    {
        LOG_INFO("access_time_policies 테이블 SELECT 성공: %d건 조회됨", fetched);
    }
    else
    {
        LOG_ERROR("access_time_policies 테이블 SELECT 쿼리 실행 실패");
        *results = NULL;
        *fields_out = NULL;
        *col_count_out = 0;
    }

    return fetched;
}

/**
 * 커넥션 불러와 ( get_connection ) 사용후 프리 ( release_connection ) 해 주면 된다.
 * 사용 예)
 */
    // #include "db_manageer.h"

    // MYSQL *conn = get_connection(g_pool);
    // if (!conn) {
    //     LOG_ERROR("DB 커넥션 실패 하여 프로그램을 종료합니다.");
    //     destroy_pool(pool);
    //     return 1;
    // }

    /**
     * NSERT INTO packet_detection_logs 
     * (src_ip, dst_ip, src_port, dst_port, protocol, ttl, matched_type, policy_id, action_taken, ai_version, ai_score, threshhold, domain, request_url, src_mac, dst_mac)
     * VALUES
     * (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);
     */
    // insert_normal_packet_detection_log( conn, "10.0.0.1", "10.0.0.2", 1234, 80, 1, 64, 3, "b00000000005",
    //                                     1, "AIv2.0", 5.5, 4.0, "example.com", "http://example.com",
    //                                     "00:11:22:33:44:55", "66:77:88:99:AA:BB", NULL  );

    // ===========================================================================

    /**
     * SELECT policy_id, domain FROM white_list_policies WHERE is_apply = 1;
     */
    // TableWhiteListPolicy *results = NULL;
    // MYSQL_FIELD *fields = NULL;
    // int col_count = 0;

    // int count = select_table_white_list_policies_apply(conn, 1, &results, &fields, &col_count);

    // if (count > 0 && results != NULL) {
    //     for (int i = 0; i < count; ++i) {
    //         print_log(&results[i], fields, col_count);  // ✅ 선택된 컬럼만 출력
    //         clear_struct_white_list_policies(&results[i]);
    //     }
    //     free(results);
    // } else {
    //     LOG_ERROR("조회 실패 또는 결과 없음");
    // }

    // ===========================================================================

    /**
     * SELECT policy_id, domain, time_zone_id, danger_level FROM black_list_policies WHERE is_apply = 1 and regex_pattern is null;
     */
    // TableBlackListPolicy *results = NULL;
    // MYSQL_FIELD *fields = NULL;
    // int col_count = 0;

    // int fetched = select_table_black_list_policies_domain(  conn,
    //                                                         1, NULL,
    //                                                         &results,
    //                                                         &fields,
    //                                                         &col_count);

    // if (fetched > 0) {
    //     // 결과 출력 + 메모리 해제
    //     print_and_free_black_list_policy_results(results, fields, col_count, fetched);
    // } else {
    //     printf("조회된 결과가 없습니다.\n");
    // }

    // ===========================================================================

    /**
     * SELECT policy_id, regex_pattern, time_zone_id, danger_level FROM black_list_policies WHERE is_apply = 1 and domain is null;
     */
    // TableBlackListPolicy *results = NULL;
    // MYSQL_FIELD *fields = NULL;
    // int col_count = 0;

    // int fetched = select_table_black_list_policies_regex_pattern(   conn,
    //                                                                 1, NULL,
    //                                                                 &results,
    //                                                                 &fields,
    //                                                                 &col_count  );

    // if (fetched > 0) {
    //     // 결과 출력 + 메모리 해제
    //     print_and_free_black_list_policy_results(results, fields, col_count, fetched);
    // } else {
    //     printf("조회된 결과가 없습니다.\n");
    // }

    // ===========================================================================

    /**
     * SELECT time_zone_id, utc, start_time, end_time, days_of_week FROM access_time_policies;
     */
    // TableAccessTimePolicy *results = NULL;
    // MYSQL_FIELD *fields = NULL;
    // int col_count = 0;

    // int fetched = select_all_access_time_policies(conn, &results, &fields, &col_count);

    // if (fetched > 0) {
    //     for (int i = 0; i < fetched; i++) {
    //         printf("Row %d:\n", i+1);
    //         printf("  time_zone_id: %s\n", results[i].time_zone_id);
    //         printf("  utc: %d\n", results[i].utc);
    //         printf("  start_time: %s\n", results[i].start_time);
    //         printf("  end_time: %s\n", results[i].end_time);
    //         printf("  days_of_week: %d\n", results[i].days_of_week);
    //     }
    // }

    // ===========================================================================

    // release_connection(g_pool, conn);