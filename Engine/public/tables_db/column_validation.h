
#ifndef COLUMN_VALIDATION_H
#define COLUMN_VALIDATION_H

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <stdlib.h>

#define MAX_DESCRIPTION_LENGTH 500
#define MAX_POLICY_ID_LENGTH 12
#define MAX_POLICY_NAME_LENGTH 50
#define MAX_DOMAIN_LENGTH 512
#define MAX_VERSION_LENGTH 20

// ====== 문자열 검증 함수들 ======
bool validate_description(const void *description);
bool validate_policy_id(const void *policy_id);
bool validate_policy_name(const void *policy_name);
bool validate_domain(const void *domain);
bool validate_ip_address(const void *ip);
bool validate_port(int port);
bool validate_mac_address(const void *mac);
bool validate_url(const void *url);
bool validate_ai_version(const void *version);
bool validate_datetime(const void *datetime);

// ====== 숫자 범위 검증 함수들 ======
bool validate_score_range(double score, double min_val, double max_val);
bool validate_unsigned_byte(int value);  // 0-255 범위

#endif