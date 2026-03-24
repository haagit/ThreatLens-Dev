
#include "column_validation.h"

// 금지어 목록
const char *forbidden_words[] = {"DROP", "DELETE", "INSERT"};
const int forbidden_count = 3;

// 대소문자 무시 문자열 비교 (부분 문자열 검색)
bool contains_ignore_case(const char *haystack, const char *needle) {

    size_t hlen = strlen(haystack);
    size_t nlen = strlen(needle);

    if (nlen == 0) return true;
    if (hlen < nlen) return false;

    for (size_t i = 0; i <= hlen - nlen; i++) {
        size_t j = 0;
        while (j < nlen && tolower((unsigned char)haystack[i + j]) == tolower((unsigned char)needle[j])) {
            j++;
        }
        if (j == nlen) {
            return true;
        }
    }
    return false;
}

/**
 * @brief description 컬럼 검증 함수
 * - NULL 허용
 * - 공백만 있는 경우 거부
 * - 길이 제한 (예: 최대 500자 MAX_DESCRIPTION_LENGTH 사용)
 * - 금지어 포함 여부 체크 (예: "DROP", "DELETE", "INSERT" 등)
 * @param description 검증할 description 값 (char *)
 * @return true 유효한 description, false 유효하지 않은 description
 */
bool validate_description(const void *description) {

    char *str_description = (char *)description;

    // NULL 허용
    if (str_description == NULL) {
        return true;
    }

    // 공백만 있는 경우 거부
    int only_space = 1;
    for (int i = 0; str_description[i] != '\0'; i++) {
        if (!isspace((unsigned char)str_description[i])) {
            only_space = 0;
            break;
        }
    }
    if (only_space) {
        return false;
    }

    // 길이 제한
    if (strlen(str_description) > MAX_DESCRIPTION_LENGTH) {
        return false;
    }

    // 금지어 체크 (대소문자 무시)
    for (int i = 0; i < forbidden_count; i++) {
        if (contains_ignore_case(str_description, forbidden_words[i])) {
            return false;
        }
    }

    return true;
}

// ===== IP 주소 검증 =====
// IPv4 형식 (예: 192.168.1.1) 검증
bool validate_ip_address(const void *ip) {
    const char *ip_str = (const char *)ip;
    if (!ip_str || strlen(ip_str) == 0) return false;

    int octets[4];
    int count = sscanf(ip_str, "%d.%d.%d.%d", &octets[0], &octets[1], &octets[2], &octets[3]);
    
    if (count != 4) return false;
    
    for (int i = 0; i < 4; i++) {
        if (octets[i] < 0 || octets[i] > 255) return false;
    }
    return true;
}

// ===== 포트 번호 검증 =====
// 포트 범위: 0-65535
bool validate_port(int port) {
    return port >= 0 && port <= 65535;
}

// ===== MAC 주소 검증 =====
// 형식: XX:XX:XX:XX:XX:XX (예: 00:11:22:33:44:55)
bool validate_mac_address(const void *mac) {
    const char *mac_str = (const char *)mac;
    if (!mac_str || strlen(mac_str) != 17) return false;
    
    for (int i = 0; i < 17; i++) {
        if (i % 3 == 2) {
            if (mac_str[i] != ':') return false;
        } else {
            if (!isxdigit((unsigned char)mac_str[i])) return false;
        }
    }
    return true;
}

// ===== URL 검증 =====
// 기본 URL 형식 체크 (http:// 또는 https://로 시작)
bool validate_url(const void *url) {
    const char *url_str = (const char *)url;
    if (!url_str || strlen(url_str) == 0) return false;
    
    return (strncmp(url_str, "http://", 7) == 0 || 
            strncmp(url_str, "https://", 8) == 0);
}

// ===== 도메인 검증 =====
// 기본 도메인 형식 체크
bool validate_domain(const void *domain) {
    const char *domain_str = (const char *)domain;
    size_t domain_len = strlen(domain_str);
    if (!domain_str || domain_len == 0) return false;
    if (domain_len > MAX_DOMAIN_LENGTH) return false;
    
    // 최소 조건: 점(.)을 포함해야 함
    if (strchr(domain_str, '.') == NULL) return false;
    
    return true;
}

// ===== Policy ID 검증 =====
// 형식: 12자 알파뉴메릭 문자열
bool validate_policy_id(const void *policy_id) {
    
    const char *id_str = (const char *)policy_id;

    if (!id_str) return true;               // NULL 허용

    if (strlen(id_str) == 0) return true;   // 빈 문자열도 허용

    if (!id_str || strlen(id_str) == 0) return false;

    if (strlen(id_str) > MAX_POLICY_ID_LENGTH) return false;
    
    // 알파뉴메릭만 허용
    for (size_t i = 0; id_str[i] != '\0'; i++) {
        if (!isalnum((unsigned char)id_str[i])) return false;
    }
    return true;
}

// ===== Policy Name 검증 =====
bool validate_policy_name(const void *policy_name) {
    const char *name_str = (const char *)policy_name;
    size_t name_len = strlen(name_str);
    if (!name_str || name_len == 0) return false;
    if (name_len > MAX_POLICY_NAME_LENGTH) return false;
    
    // 공백만 있는 경우 거부
    int only_space = 1;
    for (size_t i = 0; name_str[i] != '\0'; i++) {
        if (!isspace((unsigned char)name_str[i])) {
            only_space = 0;
            break;
        }
    }
    return !only_space;
}

// ===== AI 버전 검증 =====
// 예: "AIv2.0", "AIv1.5.3" 형식
bool validate_ai_version(const void *version) {
    const char *ver_str = (const char *)version;
    size_t ver_len = strlen(ver_str);
    if (!ver_str || ver_len == 0) return false;
    if (ver_len > MAX_VERSION_LENGTH) return false;
    
    // "AIv" 또는 "v"로 시작해야 함
    if (strncmp(ver_str, "AIv", 3) != 0 && strncmp(ver_str, "v", 1) != 0) {
        return false;
    }
    return true;
}

// ===== DATETIME 검증 =====
// 형식: YYYY-MM-DD HH:MM:SS.ffffff (27글자)
bool validate_datetime(const void *datetime) {
    const char *dt_str = (const char *)datetime;
    if (!dt_str || strlen(dt_str) != 26) return false;  // 26 + 1(null)
    
    // 기본 형식 체크
    int year, month, day, hour, minute, second, microsecond;
    int count = sscanf(dt_str, "%d-%d-%d %d:%d:%d.%d", 
                      &year, &month, &day, &hour, &minute, &second, &microsecond);
    
    if (count != 7) return false;
    if (month < 1 || month > 12) return false;
    if (day < 1 || day > 31) return false;
    if (hour < 0 || hour > 23) return false;
    if (minute < 0 || minute > 59) return false;
    if (second < 0 || second > 59) return false;
    
    return true;
}

// ===== 범위 검증 (double) =====
bool validate_score_range(double score, double min_val, double max_val) {
    return score >= min_val && score <= max_val;
}

// ===== 부호 없는 바이트 검증 (0-255) =====
bool validate_unsigned_byte(int value) {
    return value >= 0 && value <= 255;
}

// 테스트용 main 함수
// int main() {
//     const char *tests[] = {
//         NULL,
//         "",
//         "   ",
//         "정상적인 메모입니다.",
//         "이 메모는 너무 길어서 500자를 초과합니다....................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................................",
//         "DROP TABLE users;"
//     };

//     for (int i = 0; i < 6; i++) {
//         bool result = validate_description(tests[i]);
//         printf("Test %d: %s -> %s\n", i+1,
//                tests[i] ? tests[i] : "NULL",
//                result ? "VALID" : "INVALID");
//     }

//     return 0;
// }
