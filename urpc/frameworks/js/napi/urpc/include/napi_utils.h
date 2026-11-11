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

#ifndef NETSTACK_NAPI_UTILS_H
#define NETSTACK_NAPI_UTILS_H

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <string>
#include <vector>

#include "napi/native_api.h"
#include "securec.h"
#include "uv.h"

namespace OHOS::NetStackExt::CommonUtils {
struct SecureData : public std::string {
    ~SecureData()
    {
        (void)memset_s(data(), size(), 0, size());
    }
};
} // namespace OHOS::NetStackExt::CommonUtils

namespace OHOS::NetStackExt::NapiUtils {
napi_valuetype GetValueType(napi_env env, napi_value value);

/* named property */
bool HasNamedProperty(napi_env env, napi_value object, const std::string &propertyName);

napi_value GetNamedProperty(napi_env env, napi_value object, const std::string &propertyName);

void SetNamedProperty(napi_env env, napi_value object, const std::string &name, napi_value value);

/* UINT32 */
napi_value CreateUint32(napi_env env, uint32_t code);

uint32_t GetUint32FromValue(napi_env env, napi_value value);

uint32_t GetUint32Property(napi_env env, napi_value object, const std::string &propertyName);

/* INT32 */
napi_value CreateInt32(napi_env env, int32_t code);

int32_t GetInt32FromValue(napi_env env, napi_value value);

int32_t GetInt32Property(napi_env env, napi_value object, const std::string &propertyName);

/* String UTF8 */
napi_value CreateStringUtf8(napi_env env, const std::string &str);

std::string GetStringFromValueUtf8(napi_env env, napi_value value);

std::string GetStringPropertyUtf8(napi_env env, napi_value object, const std::string &propertyName);

/* object */
napi_value CreateObject(napi_env env);

/* undefined */
napi_value GetUndefined(napi_env env);

/* reference */
napi_ref CreateReference(napi_env env, napi_value callback);

napi_value GetReference(napi_env env, napi_ref ref);

void DeleteReference(napi_env env, napi_ref &ref);

/* boolean */
napi_value GetBoolean(napi_env env, bool value);

/* array */
uint32_t GetArrayLength(napi_env env, napi_value arr);
napi_value GetArrayElement(napi_env env, napi_value arr, uint32_t index);

/* error */
napi_value CreateErrorMessage(napi_env env, uint32_t errorCode, const std::string &errorMessage);

/* global */
napi_value GetGlobal(napi_env env);

napi_value GetValueFromGlobal(napi_env env, const std::string &className);

/* new instance */
napi_value NewInstance(napi_env env, napi_value constructor, size_t argc, const napi_value *argv);

/* libuv */
using UvHandler = std::function<void()>;

struct UvHandlerQueue : public std::queue<UvHandler> {
    UvHandler Pop();
    void Push(const UvHandler &handler);
    bool Empty();

private:
    std::mutex mutex;
};

void CreateUvQueueWork(napi_env env, void *data, void(handler)(uv_work_t *, int status));
} // namespace OHOS::NetStackExt::NapiUtils

/* log */
static constexpr uint32_t NETSTACK_MAX_BUFFER_SIZE = 4096;

static inline void NetStackStripFormatString(const std::string &prefix, std::string &str)
{
    for (auto pos = str.find(prefix, 0); pos != std::string::npos; pos = str.find(prefix, pos)) {
        str.erase(pos, prefix.size());
    }
}

static inline void NetStackVPrintLog(const std::string &fmt, va_list args)
{
    char buf[NETSTACK_MAX_BUFFER_SIZE] = {0};
    int ret = vsnprintf_s(buf, sizeof(buf), sizeof(buf) - 1, fmt.c_str(), args);
    if (ret < 0) {
        return;
    }
    printf("%s\r\n", buf);
    fflush(stdout);
}

static inline void NetStackPrintLog(const char *fmt, ...)
{
    std::string newFmt(fmt);
    NetStackStripFormatString("{public}", newFmt);
    NetStackStripFormatString("{private}", newFmt);
    va_list args;
    va_start(args, fmt);
    NetStackVPrintLog(newFmt, args);
    va_end(args);
}

#define NETSTACK_HILOG_PRINT(Level, fmt, ...) \
    NetStackPrintLog("NETSTACK %s " fmt, #Level, ##__VA_ARGS__)

#define NETSTACK_LOGE(fmt, ...) NETSTACK_HILOG_PRINT(ERROR, fmt, ##__VA_ARGS__)

#define NETSTACK_LOGI(fmt, ...) NETSTACK_HILOG_PRINT(INFO, fmt, ##__VA_ARGS__)

#define NETSTACK_LOGD(fmt, ...) NETSTACK_HILOG_PRINT(DEBUG, fmt, ##__VA_ARGS__)

#endif /* NETSTACK_NAPI_UTILS_H */