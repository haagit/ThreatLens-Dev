#pragma once
#include "engine_define.h"

// 서버 응답 담을 구조체
struct ResponseBuffer 
{
    char* data;
    size_t size;
};

int init_url_client(void);
int create_curl_handle(CURL** out_handle);
void close_curl(CURL* curl);
int request_url_classification(CURL* curl, ParseMeta* meta);
void free_url_client(void) ;

size_t write_cb(void* ptr, size_t size, size_t nmemb, void* userdata);