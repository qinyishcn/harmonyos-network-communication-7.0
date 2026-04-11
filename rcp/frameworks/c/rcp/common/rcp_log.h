/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef RCP_LOG_C_H
#define RCP_LOG_C_H

#ifdef __cplusplus
#include <cstring>
#else
#include <string.h>
#endif

#if !defined(_WIN32) && !defined(__APPLE__) && !defined(USE_RCP_LOG)
#include "hilog/log.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

#if !defined(_WIN32) && !defined(__APPLE__) && !defined(USE_RCP_LOG)

#ifndef RCP_HILOG_PRINT

#undef LOG_TAG
#define LOG_TAG "RCPC"

#undef LOG_DOMAIN
#define LOG_DOMAIN 0xD0015C5

#define RCP_HILOG_PRINT(Level, fmt, ...) \
    (void)HILOG_##Level(LOG_CORE, " " fmt, ##__VA_ARGS__)
#endif

#else

void RcpPrintLog(const char *fmt, ...);
#define RCP_HILOG_PRINT(Level, fmt, ...) \
    RcpPrintLog("RCP %s " fmt "\n", #Level, ##__VA_ARGS__)

#endif

#define RCP_C_LOGE(fmt, ...) RCP_HILOG_PRINT(ERROR, fmt, ##__VA_ARGS__)
#define RCP_C_LOGI(fmt, ...) RCP_HILOG_PRINT(INFO, fmt, ##__VA_ARGS__)
#define RCP_C_LOGD(fmt, ...) RCP_HILOG_PRINT(DEBUG, fmt, ##__VA_ARGS__)

#ifdef __cplusplus
}
#endif

#endif /* RCP_LOG_C_H */
