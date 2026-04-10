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

#include "napi/native_api.h"
#include "napi/native_node_api.h"
#include "../../rcp/utils/include/rcp_native_log.h"
#include <cstdint>

#ifndef NODE_RCP
extern const char _binary_collaboration_urpc_abc_start[];
extern const char _binary_collaboration_urpc_js_start[];
extern const char _binary_collaboration_urpc_abc_end[];
extern const char _binary_collaboration_urpc_js_end[];

extern "C" __attribute__((visibility("default"))) void NAPI_collaboration_urpc_GetJSCode(const char **buff, int *len)
{
    if (buff != nullptr) {
        *buff = _binary_collaboration_urpc_js_start;
    }

    if (len != nullptr) {
        *len = (int)(_binary_collaboration_urpc_js_end - _binary_collaboration_urpc_js_start);
    }
}

extern "C" __attribute__((visibility("default"))) void NAPI_collaboration_urpc_GetABCCode(const char **buff, int *len)
{
    if (buff != nullptr) {
        *buff = _binary_collaboration_urpc_abc_start;
    }
    if (len != nullptr) {
        *len = (int)(_binary_collaboration_urpc_abc_end - _binary_collaboration_urpc_abc_start);
    }
}
#endif

namespace {
    static napi_ref errorConstructorRef = nullptr;
    
    static napi_value CreateBusinessError64(napi_env env, int64_t code, const char* message) {
        napi_value error;
        napi_value messageStr;
        napi_create_string_utf8(env, message, NAPI_AUTO_LENGTH, &messageStr);
        napi_create_error(env, nullptr, messageStr, &error);
        
        napi_value codeValue;
        napi_create_int64(env, code, &codeValue);
        napi_set_named_property(env, error, "code", codeValue);
        
        napi_value nameValue;
        napi_create_string_utf8(env, "BusinessError", NAPI_AUTO_LENGTH, &nameValue);
        napi_set_named_property(env, error, "name", nameValue);
        
        return error;
    }
    
    static napi_value CreateBusinessError32(napi_env env, int32_t code, const char* message) {
        napi_value error;
        napi_value messageStr;
        napi_create_string_utf8(env, message, NAPI_AUTO_LENGTH, &messageStr);
        napi_create_error(env, nullptr, messageStr, &error);
        
        napi_value codeValue;
        napi_create_int32(env, code, &codeValue);
        napi_set_named_property(env, error, "code", codeValue);
        
        napi_value nameValue;
        napi_create_string_utf8(env, "BusinessError", NAPI_AUTO_LENGTH, &nameValue);
        napi_set_named_property(env, error, "name", nameValue);
        
        return error;
    }
    
    static napi_value UrpcStubCreate(napi_env env, napi_callback_info info) {
        napi_get_cb_info(env, info, nullptr, nullptr, nullptr, nullptr);
        napi_value error = CreateBusinessError32(env, 401, 
            "Parameter error.");
        
        napi_throw(env, error);
        return nullptr;
    }
    
    static napi_value UrpcStubCall(napi_env env, napi_callback_info info) {
        napi_get_cb_info(env, info, nullptr, nullptr, nullptr, nullptr);
        const int64_t ERROR_CODE = 10079100999LL;
        napi_value error = CreateBusinessError64(env, ERROR_CODE, "Urpc stub not found.");
        napi_throw(env, error);
        return nullptr;
    }
    
    static napi_value UrpcStubCancel(napi_env env, napi_callback_info info) {
        napi_get_cb_info(env, info, nullptr, nullptr, nullptr, nullptr);
        const int64_t ERROR_CODE = 1007910099LL;
        napi_value error = CreateBusinessError64(env, ERROR_CODE, "Urpc stub not found.");
        napi_throw(env, error);
        return nullptr;
    }
    
    static napi_value UrpcStubDestroy(napi_env env, napi_callback_info info) {
        napi_get_cb_info(env, info, nullptr, nullptr, nullptr, nullptr);
        const int64_t ERROR_CODE = 10079100999LL;
        napi_value error = CreateBusinessError64(env, ERROR_CODE, "Urpc stub not found.");
        napi_throw(env, error);
        return nullptr;
    }
    
    static napi_value UrpcStubConstructor(napi_env env, napi_callback_info info) {
        size_t argc = 1;
        napi_value args[1] = {nullptr};
        napi_value thisArg = nullptr;
        
        napi_get_cb_info(env, info, &argc, args, &thisArg, nullptr);
        
        int32_t id = -1;
        if (argc > 0) {
            napi_get_value_int32(env, args[0], &id);
        }
        
        napi_value idValue;
        napi_create_int32(env, id, &idValue);
        
        napi_property_descriptor idDesc = {
            "id", nullptr, nullptr, nullptr, nullptr, idValue,
            napi_default, nullptr
        };
        napi_define_properties(env, thisArg, 1, &idDesc);
        
        return thisArg;
    }
    
    static napi_value InitModule(napi_env env, napi_value exports) {
        napi_value global;
        napi_get_global(env, &global);
        
        napi_value errorConstructor;
        napi_get_named_property(env, global, "Error", &errorConstructor);
        napi_create_reference(env, errorConstructor, 1, &errorConstructorRef);
        
        napi_property_descriptor stubMethods[] = {
            {"call", nullptr, UrpcStubCall, nullptr, nullptr, nullptr, napi_default, nullptr},
            {"cancel", nullptr, UrpcStubCancel, nullptr, nullptr, nullptr, napi_default, nullptr},
            {"destroy", nullptr, UrpcStubDestroy, nullptr, nullptr, nullptr, napi_default, nullptr}
        };
        
        napi_value constructor;
        napi_define_class(env, "UrpcStub", NAPI_AUTO_LENGTH, 
                         UrpcStubConstructor, nullptr,
                         sizeof(stubMethods) / sizeof(stubMethods[0]),
                         stubMethods, &constructor);
        
        napi_set_named_property(env, exports, "UrpcStub", constructor);
        
        napi_property_descriptor funcs[] = {
            {"urpcStubCreate", nullptr, UrpcStubCreate, nullptr, nullptr, nullptr, napi_default, nullptr}
        };
        napi_define_properties(env, exports, 1, funcs);
        
        return exports;
    }
}

#ifndef NODE_RCP
static napi_module_with_js g_urpcModule = {
    .nm_version = 1,
    .nm_flags = 0,
    .nm_filename = nullptr,
    .nm_register_func = InitModule,
    .nm_modname = "collaboration.urpc",
    .nm_priv = nullptr,
    .nm_get_abc_code = NAPI_collaboration_urpc_GetABCCode,
    .nm_get_js_code = NAPI_collaboration_urpc_GetJSCode,
};
#else
static napi_module g_urpcModule = {
    .nm_version = 1,
    .nm_flags = 0,
    .nm_filename = nullptr,
    .nm_register_func = InitModule,
    .nm_modname = "collaboration.urpc",
    .nm_priv = nullptr,
    .reserved = {nullptr},
};
#endif

extern "C" __attribute__((constructor)) void RegisterModule() {
#ifndef NODE_RCP
    napi_module_with_js_register(&g_urpcModule);
#else
    napi_module_register(&g_urpcModule);
#endif
}