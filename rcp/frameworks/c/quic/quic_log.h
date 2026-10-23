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

#ifndef QUIC_LOG_H
#define QUIC_LOG_H

#include "rcp_log.h"

#ifdef __cplusplus
extern "C" {
#endif

void QuicLogError(const char *fmt, ...);

void QuicLogWarning(const char *fmt, ...);

void QuicLogInfo(const char *fmt, ...);

void QuicLogDetail(const char *fmt, ...);

#define QUIC_LOGE(fmt, ...) QuicLogError(fmt, ##__VA_ARGS__)
#define QUIC_LOGI(fmt, ...) QuicLogInfo(fmt, ##__VA_ARGS__)
#define QUIC_LOGD(fmt, ...) QuicLogDetail(fmt, ##__VA_ARGS__)
#define QUIC_LOGW(fmt, ...) QuicLogWarning(fmt, ##__VA_ARGS__)

#ifdef __cplusplus
}
#endif

#endif // QUIC_LOG_H