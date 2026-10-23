/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "log.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef WIN32
#include <windows.h>
#else
#include <sys/time.h>
#include <time.h>
#include <pthread.h>
#endif

#include "securec.h"

#define EAT_LOG_BUF_SIZE 1024
#define EAT_LOG_HEXDUMP_BYTES_PER_LINE 16
#define EAT_LOG_HEXDUMP_LINE_CHARS 76

typedef struct EAT_LogModule {
    EAT_LogLevel level;
    void (*outputFunc)(EAT_LogLevel level, const char *logStr);
    struct {
        EAT_LogLevel level;
        const char *name;
    } moduleConfig[EAT_LOG_MODULE_ID_MAX];
} EAT_LogModule;

static EAT_LogModule g_logModule = {
    .level = EAT_LOG_LVL_WARNING,
    .outputFunc = NULL,
    .moduleConfig =
        {
            {EAT_LOG_LVL_WARNING, "UNKNOWN"},
            {EAT_LOG_LVL_WARNING, "API"},
            {EAT_LOG_LVL_WARNING, "CONN"},
            {EAT_LOG_LVL_WARNING, "SENDER"},
            {EAT_LOG_LVL_WARNING, "PACKER"},
            {EAT_LOG_LVL_WARNING, "SENT_MANAGER"},
            {EAT_LOG_LVL_WARNING, "RECEIVER"},
            {EAT_LOG_LVL_WARNING, "UNPACKER"},
            {EAT_LOG_LVL_WARNING, "RECEIVED_MANAGER"},
            {EAT_LOG_LVL_WARNING, "CRYPTO"},
            {EAT_LOG_LVL_WARNING, "FRAME"},
            {EAT_LOG_LVL_WARNING, "TIMER"},
            {EAT_LOG_LVL_WARNING, "DATAPATH"},
            {EAT_LOG_LVL_WARNING, "POSIX"},
            {EAT_LOG_LVL_WARNING, "BINDING"},
            {EAT_LOG_LVL_WARNING, "WORKER"},
            {EAT_LOG_LVL_WARNING, "COMMON"},
            {EAT_LOG_LVL_WARNING, "DEFINES"},
            {EAT_LOG_LVL_WARNING, "PACKET"},
            {EAT_LOG_LVL_WARNING, "LOSS_DETECTOR"},
            {EAT_LOG_LVL_WARNING, "RTT"},
            {EAT_LOG_LVL_WARNING, "CONGESTION_CONTROL"},
            {EAT_LOG_LVL_WARNING, "NETWORK_QUALITY_REPORT"},
            {EAT_LOG_LVL_WARNING, "UB"},
            {EAT_LOG_LVL_WARNING, "AGGREGATOR"},
            {EAT_LOG_LVL_WARNING, "DISCOVERY_MTU"},
            {EAT_LOG_LVL_WARNING, "STREAM_BUFFER"},
            {EAT_LOG_LVL_WARNING, "STREAM_ID_MANAGER"},
            {EAT_LOG_LVL_WARNING, "STREAM"},
            {EAT_LOG_LVL_WARNING, "PROTO"},
        },
};

const char g_hexDigits[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};

EAT_EXPORT EAT_ErrorCode EAT_LogSetLevel(EAT_LogLevel level)
{
    if (level <= EAT_LOG_LVL_FATAL) {
        g_logModule.level = level;
    } else {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }
    return EAT_ERROR_CODE_SUCCESS;
}

void EAT_LogSetModuleLogLevel(EAT_LogModuleId module, EAT_LogLevel level)
{
    if (level > EAT_LOG_LVL_FATAL) {
        return;
    }

    if (module >= EAT_LOG_MODULE_ID_MAX) {
        return;
    }

    g_logModule.moduleConfig[module].level = level;
}

EAT_EXPORT void EAT_LogSetOutputFunc(void (*outputFunc)(EAT_LogLevel level, const char *logStr))
{
    g_logModule.outputFunc = outputFunc;
}

bool EAT_LogIsON(EAT_LogLevel level, EAT_LogModuleId module)
{
    // needn't check whether level and module is valid or not
    if (((level < g_logModule.level) && (level < g_logModule.moduleConfig[module].level)) ||
        (g_logModule.outputFunc == NULL)) {
        return false;
    } else {
        return true;
    }
}

void EAT_LogWr(EAT_LogLevel level, EAT_LogModuleId module, const char *fileName, int line, const char *format, ...)
{
    char *logBuf = (char *)malloc(EAT_LOG_BUF_SIZE);
    if (logBuf == NULL) {
        return;
    }

    // get file basename with any leading directory components removed, e.g. /home/demo.c => "demo.c"
    va_list va;
    va_start(va, format);
    int len = vsprintf_s(logBuf, (size_t)EAT_LOG_BUF_SIZE, format, va);
    va_end(va);
    if (len >= 0) {
        g_logModule.outputFunc(level, logBuf);
    }
    free(logBuf);
}

void EAT_LogHexdump(EAT_LogLevel level, EAT_LogModuleId module, const uint8_t *bytesBuffer, uint32_t bufferSize)
{
    static const char HEX_DIGITS[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};
    uint32_t hexSize = ((bufferSize + 15) >> 4) * EAT_LOG_HEXDUMP_LINE_CHARS;
    char *hexStr = (char *)calloc(hexSize, sizeof(char));
    if (hexStr == NULL) {
        return;
    }

    uint32_t bytesLeft = bufferSize;
    uint32_t bytesOffset = 0;
    uint32_t hexOffset = 0;
    while (bytesLeft > 0) {
        uint32_t lineBytes = (bytesLeft > EAT_LOG_HEXDUMP_BYTES_PER_LINE) ? EAT_LOG_HEXDUMP_BYTES_PER_LINE : bytesLeft;
        bytesLeft -= lineBytes;
        hexStr[hexOffset++] = '0';
        hexStr[hexOffset++] = 'x';
        hexStr[hexOffset++] = HEX_DIGITS[(bytesOffset >> 12) & 0x0F];
        hexStr[hexOffset++] = HEX_DIGITS[(bytesOffset >> 8) & 0x0F];
        hexStr[hexOffset++] = HEX_DIGITS[(bytesOffset >> 4) & 0x0F];
        hexStr[hexOffset++] = HEX_DIGITS[bytesOffset & 0x0F];
        hexStr[hexOffset++] = ':';
        hexStr[hexOffset++] = ' ';

        const uint8_t *bytes = &bytesBuffer[bytesOffset];
        bytesOffset += lineBytes;
        for (uint32_t i = 0; i < EAT_LOG_HEXDUMP_BYTES_PER_LINE; ++i) {
            if (i < lineBytes) {
                hexStr[hexOffset++] = HEX_DIGITS[(bytes[i] >> 4) & 0x0F];
                hexStr[hexOffset++] = HEX_DIGITS[bytes[i] & 0x0F];
            } else {
                hexStr[hexOffset++] = ' ';
                hexStr[hexOffset++] = ' ';
            }
            hexStr[hexOffset++] = ' ';
        }

        hexStr[hexOffset++] = ' ';
        for (uint32_t j = 0; j < lineBytes; ++j) {
            // Replace non-printable characters and space with '.'
            hexStr[hexOffset++] = (bytes[j] > 0x20 && bytes[j] < 0x7f) ? (char)bytes[j] : '.';
        }

        hexStr[hexOffset++] = '\n';
    }

    hexStr[hexOffset] = '\0';
    g_logModule.outputFunc(level, hexStr);
    free(hexStr);
}
