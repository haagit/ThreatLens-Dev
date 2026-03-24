/**
 * @file url_classification_client.c
 * @brief - AI 서버(FastAPI) 질의를 위한 HTTP 클라이언트 모듈
 *        - 전체 url 전송, 데이터 파싱은 FastAPI : ai_function 모듈에서 진행
 * @details
 */

#include "url_classification_client.h"

/** FastAPI 서버 주소  TODO: 설정파일로 분리 */
#define AI_SERVER_URL "http://127.0.0.1:8080/predict"

static struct curl_slist* g_headers = NULL;

/**
 * @brief AI 클라이언트 초기화 (FastAPI 통신 위한 libcurl 초기화 및 공통 헤더 설정)
 *  @return int 0: 성공, -1: 실패
 */
int init_url_client(void) 
{
    if (g_headers != NULL)
    {
        LOG_ERROR("init_url_client() already called");
        return -1;
    }
    
    struct curl_slist* headers = NULL;    
    headers = curl_slist_append(headers, "Content-Type: application/json");
    if (headers == NULL)
    {
        LOG_ERROR("curl_slist_append() failed");
        return -1;
    }

    g_headers = headers;

    LOG_INFO("Initialized successfully (FastAPI: %s)", AI_SERVER_URL);

    return 0;
}

int create_curl_handle(CURL** out_handle)
{
    if (out_handle == NULL)
    {
        LOG_ERROR("out_handle is null");
        return -1;
    }

    CURL* curl;

    curl = curl_easy_init();
    if (curl == NULL)
    {
        LOG_ERROR("curl_easy_init() failed");
        return -1;
    }

    curl_easy_setopt(curl, CURLOPT_URL, AI_SERVER_URL);
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 2L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 1L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 512L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 5L);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, g_headers);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_cb);

    *out_handle = curl;

    return 0;
}

void close_curl(CURL *curl)
{
    if (curl != NULL)
        curl_easy_cleanup(curl);
}

/**
 * @brief FastAPI 서버로 URL 분석 질의 수행
 * @param url 분석할 전체 URL 문자열
 * @return float AI 점수 (0.0~1.0), 통신 실패 시 -1.0f
 */
int request_url_classification(CURL* curl, ParseMeta* meta)
{
    if (curl == NULL || meta == NULL) 
    {
        LOG_ERROR("Invalid argument: curl (%p), meta (%p)", curl, meta);
        return -1;
    }

    CURLcode res;
    struct ResponseBuffer resp = {0};
    cJSON* json = NULL;
    int result = -1;

    char json_payload[2048] = {0};
    int len = snprintf(json_payload, sizeof(json_payload), "{\"domain\":\"%s\"}", meta->domain);
    // 아키텍처 설계 연결성 : cJSON라이브러리 생성함수가 아닌 문자열 직접 조립 -> 도메인 이름에 큰따옴표나 백슬래시등 특수문자 들어오는경우 JSON구조 깨지면서 AI서버에서 파싱에러(HTTP 400/500)발생 가능 = JSON Injection
    // 다만 is_valid_doamin_chars()에서 알파벳,점,숫자,하이픈이 아닌 문자는 모두 정규화 과정 거치게 만들어 입력값 정제된 상태라서 무거운 JSON라이브러리 쓰지 않고도 데이터 직렬화 가능
    if (len < 0 || len >= sizeof(json_payload))
    {
        LOG_ERROR("JSON 직렬화 실패");
        return -1;
    }

    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, json_payload);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)len);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, (void*)&resp);

    res = curl_easy_perform(curl);
    if (res != CURLE_OK) 
    {
        LOG_ERROR("AI 서버 통신 실패: %s", curl_easy_strerror(res));
        goto cleanup;
    }

    json = cJSON_Parse(resp.data);
    if (json == NULL)
    {
        LOG_ERROR("JSON 파싱 에러");
        goto cleanup;
    }

    cJSON* score = cJSON_GetObjectItemCaseSensitive(json, "score");
    if (!cJSON_IsNumber(score)) 
    {
        LOG_ERROR("ai 점수 누락");
        goto cleanup;
    }
    meta->ai_score = (float)score->valuedouble;
    
    cJSON* version = cJSON_GetObjectItemCaseSensitive(json, "version");
    if (cJSON_IsString(version) && (version->valuestring != NULL))
    {
        strncpy(meta->ai_version, version->valuestring, sizeof(meta->ai_version));
        meta->ai_version[sizeof(meta->ai_version) - 1] = '\0';
    }
    else
    {
        LOG_ERROR("ai 버전 누락");
        goto cleanup;
    }            

    cJSON* threshold = cJSON_GetObjectItemCaseSensitive(json, "threshold");
    if (!cJSON_IsNumber(threshold))
    {
        LOG_ERROR("ai 임계값 누락");
        goto cleanup;
    }
    meta->threshold = (float)threshold->valuedouble;

    cJSON* predict = cJSON_GetObjectItemCaseSensitive(json, "pred");
    if (!cJSON_IsNumber(predict))
    {
        LOG_ERROR("예상값 누락");
        goto cleanup;
    }
    // 1: 안전, 2: 경고, 3: 차단
    meta->action_taken = (int)predict->valuedouble;


    result = 0;

cleanup:
    if (json != NULL)
        cJSON_Delete(json);
    if (resp.data != NULL)
        free(resp.data);

    return result;
}

/**
 * @brief 자원 해제 (curl 전역 자원 반납 및 헤더 해제)
 */
void free_url_client(void) 
{
    if (g_headers != NULL) 
    {
        curl_slist_free_all(g_headers);
        g_headers = NULL;
    }
    curl_global_cleanup();
    LOG_INFO("AI Classification Client: Resources free.");
}

size_t write_cb(void *ptr, size_t size, size_t nmemb, void *userdata) {
    size_t realsize = size * nmemb;
    struct ResponseBuffer* resp = (struct ResponseBuffer*)userdata;

    char* ptr_new = (char*)realloc(resp->data, resp->size + realsize + 1);
    if (!ptr_new)
        return 0;

    resp->data = ptr_new;
    memcpy(&(resp->data[resp->size]), ptr, realsize);
    resp->size += realsize;
    resp->data[resp->size] = 0;

    return realsize;
}