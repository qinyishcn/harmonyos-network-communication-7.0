/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_LOG_H
#define REMOTE_COMMUNICATION_LOG_H

#include <cstring>
#include <string>

#if !defined(_WIN32) && !defined(__APPLE__)

#include "hilog/log.h"

#ifndef RCP_NATIVE_HILOG_PRINT

#undef LOG_TAG
#define LOG_TAG "NETSTACK_RCP"

#undef LOG_DOMAIN
#define LOG_DOMAIN 0xD0015C5

#define RCP_NATIVE_HILOG_PRINT(Level, fmt, ...) \
    (void)HILOG_##Level(LOG_CORE, " " fmt, ##__VA_ARGS__)
#endif

#else

#include "securec.h"
#include <cstdarg>
#include <cstdio>

static constexpr uint32_t RCP_MAX_BUFFER_SIZE = 4096;

static void RcpStripFormatString(const std::string &prefix, std::string &str)
{
    for (auto pos = str.find(prefix, 0); pos != std::string::npos; pos = str.find(prefix, pos)) {
        str.erase(pos, prefix.size());
    }
}

static void RcpPrintLog(const char *fmt, ...)
{
    std::string newFmt(fmt);
    RcpStripFormatString("{public}", newFmt);
    RcpStripFormatString("{private}", newFmt);

    va_list args;
    va_start(args, fmt);

    char buf[RCP_MAX_BUFFER_SIZE] = {0};
    int ret = vsnprintf_s(buf, sizeof(buf), sizeof(buf) - 1, newFmt.c_str(), args);
    if (ret < 0) {
        va_end(args);
        return;
    }
    va_end(args);

    printf("%s\r\n", buf);
    fflush(stdout);
}

#define RCP_NATIVE_HILOG_PRINT(Level, fmt, ...) \
    RcpPrintLog("NETSTACK %s " fmt, #Level, ##__VA_ARGS__)

#endif /* !defined(_WIN32) && !defined(__APPLE__) */

#define RCP_LOGE(fmt, ...) (void)HILOG_ERROR(LOG_CORE, " " fmt, ##__VA_ARGS__)

#define RCP_LOGI(fmt, ...) (void)HILOG_INFO(LOG_CORE, " " fmt, ##__VA_ARGS__)

#define RCP_LOGD(fmt, ...) (void)HILOG_ERROR(LOG_CORE, " " fmt, ##__VA_ARGS__)

#endif /* REMOTE_COMMUNICATION_LOG_H */
