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

#ifndef URPC_NAPI_PARSER_H
#define URPC_NAPI_PARSER_H

#include <cstdint>

#include "napi/native_api.h"
#include "urpc.h"

template <typename CppClass> struct NapiParserTsToCpp {
    explicit NapiParserTsToCpp(CppClass &paraCppObject) : cppObject(paraCppObject) {}
    virtual uint32_t Parse(napi_env env, napi_value arg) = 0;
    virtual ~NapiParserTsToCpp() = default;
    CppClass &cppObject;
};

template <typename T> struct NapiParserCppToTs {
    explicit NapiParserCppToTs(T &t) : cppObject(t) {}
    virtual uint32_t Parse(napi_env env, napi_value &result) = 0;
    virtual ~NapiParserCppToTs() = default;
    const T &cppObject;
};

#define DEFINE_CLASS_NAPI_PARSER(className)                                               \
    struct className##NapiParser : public NapiParserTsToCpp<className> {                  \
        explicit className##NapiParser(className &t) : NapiParserTsToCpp<className>(t) {} \
        uint32_t Parse(napi_env env, napi_value arg) override;                            \
        ~className##NapiParser() override = default;                                      \
    }

namespace OHOS::NetStackExt::Urpc {
using namespace ::Urpc;

DEFINE_CLASS_NAPI_PARSER(urpc_config);

/** errno from last caPath readability check in urpc_configNapiParser::Parse; 0 if readable or empty. */
int32_t GetUrpcCaPathAccessErrno();
} // namespace OHOS::NetStackExt::Urpc
#endif