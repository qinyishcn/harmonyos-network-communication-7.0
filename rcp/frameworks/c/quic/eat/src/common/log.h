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

#ifndef EAT_LOG_H
#define EAT_LOG_H

#include <stdint.h>
#include <string.h>

#include "api.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum EAT_LogModuleId {
    EAT_LOG_MODULE_ID_MIN = 0,
    EAT_LOG_MODULE_ID_UNKNOWN = EAT_LOG_MODULE_ID_MIN,
    EAT_LOG_MODULE_ID_API,
    EAT_LOG_MODULE_ID_CONN,
    EAT_LOG_MODULE_ID_SENDER,
    EAT_LOG_MODULE_ID_PACKER,
    EAT_LOG_MODULE_ID_SENT_MANAGER,
    EAT_LOG_MODULE_ID_RECEIVER,
    EAT_LOG_MODULE_ID_UNPACKER,
    EAT_LOG_MODULE_ID_RECEIVED_MANAGER,
    EAT_LOG_MODULE_ID_CRYPTO,
    EAT_LOG_MODULE_ID_FRAME,
    EAT_LOG_MODULE_ID_TIMER,
    EAT_LOG_MODULE_ID_DATAPATH,
    EAT_LOG_MODULE_ID_POSIX,
    EAT_LOG_MODULE_ID_BINDING,
    EAT_LOG_MODULE_ID_WORKER,
    EAT_LOG_MODULE_ID_COMMON,
    EAT_LOG_MODULE_ID_DEFINES,
    EAT_LOG_MODULE_ID_PACKET,
    EAT_LOG_MODULE_ID_LOSS_DETECTOR,
    EAT_LOG_MODULE_ID_RTT,
    EAT_LOG_MODULE_ID_CC,
    EAT_LOG_MODULE_ID_NETWORK_QUALITY_REPORT,
    EAT_LOG_MODULE_ID_UB,
    EAT_LOG_MODULE_ID_AGGREGATOR,
    EAT_LOG_MODULE_ID_DISCOVERY_MTU,
    EAT_LOG_MODULE_ID_STREAM_BUFFER,
    EAT_LOG_MODULE_ID_STREAM_ID_MANAGER,
    EAT_LOG_MODULE_ID_STREAM,
    EAT_LOG_MODULE_ID_PROTO,
    EAT_LOG_MODULE_ID_MAX,
} EAT_LogModuleId;

void EAT_LogSetModuleLogLevel(EAT_LogModuleId module, EAT_LogLevel level);

__attribute__((format(printf, 5, 6))) void EAT_LogWr(EAT_LogLevel level, EAT_LogModuleId module, const char *fileName,
    int line, const char *format, ...);

void EAT_LogHexdump(EAT_LogLevel level, EAT_LogModuleId module, const uint8_t *bytesBuffer, uint32_t bufferSize);

bool EAT_LogIsON(EAT_LogLevel level, EAT_LogModuleId module);

#define EAT_LOG(level_, moduleId_, frm_, ...)                                           \
    do {                                                                                \
        if (EAT_LogIsON(level_, moduleId_)) {                                           \
            EAT_LogWr(level_, moduleId_, __FILE__, __LINE__, frm_ "\n", ##__VA_ARGS__); \
        }                                                                               \
    } while (0)

#define EAT_LOG_IF(condition_, level_, frm_, ...)                            \
    do {                                                                     \
        if (condition_) {                                                    \
            EAT_LOG(level_, EAT_LOG_MODULE_ID_CURRENT, frm_, ##__VA_ARGS__); \
        }                                                                    \
    } while (0)

#define EAT_LOG_FATAL(frm_, ...) EAT_LOG(EAT_LOG_LVL_FATAL, EAT_LOG_MODULE_ID_CURRENT, frm_, ##__VA_ARGS__)
#define EAT_LOG_ERR(frm_, ...) EAT_LOG(EAT_LOG_LVL_ERROR, EAT_LOG_MODULE_ID_CURRENT, frm_, ##__VA_ARGS__)
#define EAT_LOG_WARN(frm_, ...) EAT_LOG(EAT_LOG_LVL_WARNING, EAT_LOG_MODULE_ID_CURRENT, frm_, ##__VA_ARGS__)
#define EAT_LOG_INFO(frm_, ...) EAT_LOG(EAT_LOG_LVL_INFO, EAT_LOG_MODULE_ID_CURRENT, frm_, ##__VA_ARGS__)

#ifdef EAT_ENABLE_DETAIL_LOG
#define EAT_LOG_DTL(frm_, ...) EAT_LOG(EAT_LOG_LVL_DETAIL, EAT_LOG_MODULE_ID_CURRENT, frm_, ##__VA_ARGS__)
#define EAT_LOG_HEX(level_, bytesIn_, byteSize_)                                                       \
    do {                                                                                               \
        if (EAT_LogIsON(level_, EAT_LOG_MODULE_ID_CURRENT)) {                                          \
            EAT_LogHexdump(level_, EAT_LOG_MODULE_ID_CURRENT, (const uint8_t *)(bytesIn_), byteSize_); \
        }                                                                                              \
    } while (0)
#else
#define EAT_LOG_DTL(frm_, ...)
#define EAT_LOG_HEX(level_, bytesIn_, byteSize_)
#endif

#ifdef __cplusplus
}
#endif
#endif