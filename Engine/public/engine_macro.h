#pragma once
#include "engine_function.h"

#define LOG_INFO(fmt, ...)  write_log("INFO",  __FILE__, __func__, __LINE__, fmt, ##__VA_ARGS__)
#define LOG_WARN(fmt, ...) write_log("DEBUG", __FILE__, __func__, __LINE__, fmt, ##__VA_ARGS__)
#define LOG_DEBUG(fmt, ...) write_log("DEBUG", __FILE__, __func__, __LINE__, fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...) write_log("ERROR", __FILE__, __func__, __LINE__, fmt, ##__VA_ARGS__)

# define IS_HTTP_PORT(p) ((p) == 80 || (p) == 8080)

#define IFNAME_SERVER "eno3"
#define IFNAME_CLIENT "eno4"
