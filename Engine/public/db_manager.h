
#pragma once
// #include "engine_define.h"

#include "table_access_time_policies.h"
#include "table_white_list_policies.h"
#include "table_black_list_policies.h"
#include "table_packet_detection_logs.h"
#include "table_admin_access_logs.h"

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
                                        const char *description);

int select_table_white_list_policies_apply( MYSQL *conn,
                                            int is_apply,
                                            TableWhiteListPolicy **results,
                                            MYSQL_FIELD **fields_out,
                                            int *col_count_out );

int select_table_black_list_policies_domain(    MYSQL *conn,
                                                int is_apply,
                                                const char *regex_pattern,
                                                TableBlackListPolicy **results,
                                                MYSQL_FIELD **fields_out,
                                                int *col_count_out);

int select_table_black_list_policies_regex_pattern( MYSQL *conn,
                                                    int is_apply,
                                                    const char *regex_pattern,
                                                    TableBlackListPolicy **results,
                                                    MYSQL_FIELD **fields_out,
                                                    int *col_count_out);

int select_all_access_time_policies(MYSQL *conn,
                                    TableAccessTimePolicy **results,
                                    MYSQL_FIELD **fields_out,
                                    int *col_count_out);