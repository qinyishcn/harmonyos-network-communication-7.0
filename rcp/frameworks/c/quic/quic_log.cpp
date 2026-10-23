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

#include <cstdarg>
#include <cstdio>

#include "securec.h"
#include "quic_log.h"
#include "hilog/log.h"
#include "rcp_log.h"

static char* QuicLogInternal(const char *fmt, va_list args)
{
    static char buf[4096] = {0};
    int ret = vsnprintf_s(buf, sizeof(buf), sizeof(buf) - 1, fmt, args);
    if (ret < 0) {
        return nullptr;
    }
    return buf;
}

void QuicLogError(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    auto str = QuicLogInternal(fmt, args);
    if (str == nullptr) {
        return;
    }
    RCP_C_LOGE("QUIC:%{public}s", str);
    va_end(args);
}

void QuicLogWarning(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    auto str = QuicLogInternal(fmt, args);
    if (str == nullptr) {
        return;
    }
    RCP_C_LOGW("QUIC:%{public}s", str);
    va_end(args);
}

void QuicLogInfo(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    auto str = QuicLogInternal(fmt, args);
    if (str == nullptr) {
        return;
    }
    RCP_C_LOGI("QUIC:%{public}s", str);
    va_end(args);
}

void QuicLogDetail(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    auto str = QuicLogInternal(fmt, args);
    if (str == nullptr) {
        return;
    }
    RCP_C_LOGD("QUIC:%{public}s", str);
    va_end(args);
}