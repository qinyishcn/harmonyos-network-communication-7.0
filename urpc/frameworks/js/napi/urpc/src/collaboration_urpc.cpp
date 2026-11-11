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

#include <thread>
#include <unordered_map>
#include <vector>
#include <unistd.h>
#include <cstdint>

#include "securec.h"
#include "napi/native_node_api.h"
#include "napi_utils.h"
#include "napi_manager.h"
#include "napi_parser.h"
#include "napi_flowbuf.h"
#include "urpc.h"
#include "types.h"
#include <hilog/log.h>
#include "collaboration_urpc_js_assets.h"

using namespace Urpc;

// if your module name is xxx, the functions is NAPI_xxx_GetJSCode
// if your module name is yyy.xxx, the functions is NAPI_yyy_xxx_GetJSCode
extern "C" __attribute__((visibility("default"))) void NAPI_collaboration_urpc_GetJSCode(const char **buf, int *bufLen)
{
    if (buf != nullptr) {
        *buf = &BINARY_COLLABORATION_URPC_JS_START;
    }

    if (bufLen != nullptr) {
        *bufLen = static_cast<int>(&BINARY_COLLABORATION_URPC_JS_END - &BINARY_COLLABORATION_URPC_JS_START);
    }
}
// if your module name is xxx, the functions is NAPI_xxx_GetABCCode
// if your module name is yyy.xxx, the functions is NAPI_yyy_xxx_GetABCCode
extern "C" __attribute__((visibility("default"))) void NAPI_collaboration_urpc_GetABCCode(const char **buf, int *buflen)
{
    if (buf != nullptr) {
        *buf = &BINARY_COLLABORATION_URPC_ABC_START;
    }
    if (buflen != nullptr) {
        *buflen = static_cast<int>(&BINARY_COLLABORATION_URPC_ABC_END - &BINARY_COLLABORATION_URPC_ABC_START);
    }
}

namespace OHOS::NetStackExt::Urpc {
static constexpr const uint32_t PERMISSION_DENIED = 201;
static constexpr const uint32_t PARAMETER_ERROR = 401;
static constexpr const uint64_t BIG_ERROR_CODE_BASE = 10079100000;
static constexpr const uint64_t ERROR_CODE_STUB_NOT_FOUND = BIG_ERROR_CODE_BASE + 999;
static constexpr const uint64_t ERROR_CODE_FUNC_NAME_ERROR = BIG_ERROR_CODE_BASE + 998;
static constexpr const uint64_t ERROR_CODE_DESERIALIZE_ERROR = BIG_ERROR_CODE_BASE + 997;
static constexpr const uint64_t ERROR_CODE_STUB_IN_USE = BIG_ERROR_CODE_BASE + 996;
static constexpr const uint32_t ERROR_CODE_BASE = 1007910000;
static constexpr const uint32_t ERROR_CODE_CANCEL_STUB_NOT_FOUND = ERROR_CODE_BASE + 99;
static constexpr const uint32_t ERROR_CODE_RETURN_ERROR = ERROR_CODE_BASE + 1;
static constexpr const uint32_t ERROR_CODE_RETURN_TIMEOUT = ERROR_CODE_BASE + 2;
static constexpr const uint32_t ERROR_CODE_RETURN_CANCEL = ERROR_CODE_BASE + 3;
static constexpr const uint32_t ERROR_CODE_RETURN_DISCONNECT = ERROR_CODE_BASE + 4;
static constexpr const uint32_t ERROR_CODE_RETURN_LIMIT_REQ_NUMBER = ERROR_CODE_BASE + 5;
static constexpr const uint32_t ERROR_CODE_RETURN_LIMIT_REQ_SIZE = ERROR_CODE_BASE + 6;
static constexpr const uint32_t ERROR_CODE_RESUME_TRANSMIT_ERROR = ERROR_CODE_BASE + 8;
static constexpr uint32_t MAX_FUNCTION_COUNT = 65535;

static uint32_t g_urpcStubId = 0;
static std::shared_ptr<UrpcClient> g_urpcClient = nullptr;
static std::mutex g_mutex;
static std::unordered_map<uint32_t, std::shared_ptr<UrpcStub>> g_urpcStubMap;
static constexpr const char *const URPC_CLASS_NAME_PREFIX = "URPC_CLASS_";
static constexpr const char *const URPC_STUB = "URPC_CLASS_UrpcStub";
static constexpr const size_t STUB_CREATE_PARAM_NUM = 2;
static constexpr const size_t CALL_PARAM_NUM = 5;
static constexpr const size_t DESTROY_PARAM_NUM = 1;
static constexpr const size_t CANCEL_PARAM_NUM = 2;
static constexpr const size_t REGISTER_CONSTRUCTOR_NUM = 2;
static constexpr OHOS::HiviewDFX::HiLogLabel LABEL = {LOG_CORE, 0xD0015B0, "URPC_TAG"};

static struct {
    uint64_t errorCode;
    const char *errorMsg;
} g_errorMapper[] = {
    {PERMISSION_DENIED, "Permission denied."},
    {PARAMETER_ERROR, "Parameter error."},
    {ERROR_CODE_STUB_NOT_FOUND, "Urpc stub not found."},
    {ERROR_CODE_FUNC_NAME_ERROR, "Function name error."},
    {ERROR_CODE_DESERIALIZE_ERROR, "Deserialize failed."},
    {ERROR_CODE_STUB_IN_USE, "Urpc stub is in use."},
    {ERROR_CODE_RETURN_ERROR, "Urpc some error."},
    {ERROR_CODE_RETURN_TIMEOUT, "Timeout was reached."},
    {ERROR_CODE_RETURN_CANCEL, "Request is cancel."},
    {ERROR_CODE_RETURN_DISCONNECT, "Urpc disconnect."},
    {ERROR_CODE_RETURN_LIMIT_REQ_NUMBER, "Limit of request number."},
    {ERROR_CODE_RETURN_LIMIT_REQ_SIZE, "Limit of request size."},
    {ERROR_CODE_RESUME_TRANSMIT_ERROR, "Resume transmit error."},
};

struct StubCreateData {
    napi_async_work asyncWork = nullptr;
    napi_deferred deferred = nullptr;
    urpc_config urpcConfig;
    UrpcFunctionInfo *funcList;
    size_t funcSize;
    std::shared_ptr<UrpcStub> urpcStub = nullptr;
};

struct CallData {
    napi_env env = nullptr;
    napi_ref ref = nullptr;
    uint8_t *reqBuf = nullptr;
    NapiManager *manager = nullptr;
    napi_async_work asyncWork = nullptr;
    napi_deferred deferred = nullptr;
    std::shared_ptr<UrpcStub> urpcStub = nullptr;
};

struct DestroyResources {
    Stub *stub = nullptr;
    UrpcFunctionInfo *funcList = nullptr;
    size_t funcSize = 0;
    Session *session = nullptr;
    Instance *instance = nullptr;
    bool destroySession = false;
};

static uint32_t ConvertErrorCode(int32_t code)
{
    if (code >= 0) {
        return code;
    }
    return ERROR_CODE_BASE - code;
}

static std::string GetErrorString(uint64_t code)
{
    for (const auto &e : g_errorMapper) {
        if (code == e.errorCode) {
            return e.errorMsg;
        }
    }

    return "Unknown Error";
}

static napi_value CreateUrpcError(napi_env env, uint64_t code)
{
    napi_value err = NapiUtils::CreateObject(env);
    napi_value val = nullptr;
    if (code > static_cast<uint64_t>(UINT32_MAX)) {
        if (napi_create_bigint_uint64(env, code, &val) != napi_ok) {
            val = NapiUtils::CreateUint32(env, static_cast<uint32_t>(code));
        }
    } else {
        val = NapiUtils::CreateUint32(env, static_cast<uint32_t>(code));
    }
    NapiUtils::SetNamedProperty(env, err, "code", val);
    NapiUtils::SetNamedProperty(env, err, "data",
        NapiUtils::CreateStringUtf8(env, GetErrorString(code)));
    return err;
}

static void FreeFuncList(UrpcFunctionInfo *funcList, size_t funcSize)
{
    if (funcList == nullptr) {
        return;
    }
    for (size_t i = 0; i < funcSize; ++i) {
        if (funcList[i].name != nullptr) {
            free(const_cast<char *>(funcList[i].name));
            funcList[i].name = nullptr;
        }
    }
    free(funcList);
}

static void ReleaseDestroyResources(DestroyResources &res)
{
    if (res.stub != nullptr) {
        res.stub->Cancel();
        delete res.stub;
        res.stub = nullptr;
    }
    FreeFuncList(res.funcList, res.funcSize);
    res.funcList = nullptr;
    res.funcSize = 0;
    if (res.destroySession && res.session != nullptr) {
        delete res.session;
        res.session = nullptr;
        InstanceBuilder::Destroy(res.instance);
        res.instance = nullptr;
    }
}

/* g_mutex must be held. Requires stub refCount == 0. */
static void ExtractStubDestroyResources(const std::shared_ptr<UrpcStub> &urpcStub, DestroyResources &out)
{
    out.stub = urpcStub->stub;
    out.funcList = urpcStub->funcList;
    out.funcSize = urpcStub->funcSize;
    g_urpcStubMap.erase(urpcStub->id);
    urpcStub->stub = nullptr;
    urpcStub->funcList = nullptr;
    urpcStub->funcSize = 0;
    urpcStub->pendingDestroy.store(false);

    if (g_urpcClient != nullptr && g_urpcClient->refCount.fetch_sub(1) == 1) {
        out.session = g_urpcClient->session;
        out.instance = g_urpcClient->instance;
        g_urpcClient->session = nullptr;
        g_urpcClient->instance = nullptr;
        g_urpcClient.reset();
        g_urpcClient = nullptr;
        out.destroySession = true;
    }
}

static void TryFinishPendingDestroy(const std::shared_ptr<UrpcStub> &urpcStub)
{
    if (urpcStub == nullptr || !urpcStub->pendingDestroy.load()) {
        return;
    }
    DestroyResources res;
    {
        std::lock_guard lock(g_mutex);
        auto iter = g_urpcStubMap.find(urpcStub->id);
        if (iter == g_urpcStubMap.end() || iter->second.get() != urpcStub.get()) {
            return;
        }
        if (urpcStub->refCount.load() != 0 || !urpcStub->pendingDestroy.load()) {
            return;
        }
        ExtractStubDestroyResources(urpcStub, res);
    }
    ReleaseDestroyResources(res);
}

static void RejectDeferredSafe(napi_env env, napi_deferred deferred, uint64_t code)
{
    if (env == nullptr || deferred == nullptr) {
        return;
    }
    napi_reject_deferred(env, deferred, CreateUrpcError(env, code));
}

static void CleanupCallData(CallData *callData);

static void PostRejectAndCleanup(CallData *callData, uint64_t code)
{
    if (callData == nullptr) {
        return;
    }
    if (callData->manager == nullptr) {
        HiviewDFX::HiLog::Error(LABEL, "PostRejectAndCleanup: manager is null, drop callData without napi");
        if (callData->urpcStub != nullptr) {
            callData->urpcStub->refCount.fetch_sub(1);
        }
        if (callData->reqBuf != nullptr) {
            free(callData->reqBuf);
            callData->reqBuf = nullptr;
        }
        delete callData;
        return;
    }
    auto jsSafeHandler = [callData, code] {
        RejectDeferredSafe(callData->env, callData->deferred, code);
        CleanupCallData(callData);
    };
    callData->manager->PostUvHandler(jsSafeHandler);
}

static napi_value HasPermission(napi_env env, napi_callback_info info)
{
    (void)info;
    int testSock = socket(AF_INET, SOCK_STREAM, 0);
    if (testSock < 0 && errno == EPERM) {
        HiviewDFX::HiLog::Error(LABEL, "make tcp testSock failed errno is %{public}d %{public}s",
            errno, strerror(errno));
        napi_throw_error(env, std::to_string(PERMISSION_DENIED).c_str(),
            GetErrorString(PERMISSION_DENIED).c_str());
        return NapiUtils::GetBoolean(env, false);
    }
    if (testSock > 0) {
        close(testSock);
    }
    return NapiUtils::GetBoolean(env, true);
}

static napi_value RegisterConstructor(napi_env env, napi_callback_info info)
{
    auto undefined = NapiUtils::GetUndefined(env);
    size_t paramsCount = REGISTER_CONSTRUCTOR_NUM;
    napi_value params[REGISTER_CONSTRUCTOR_NUM] = {nullptr};
    NAPI_CALL_BASE(env, napi_get_cb_info(env, info, &paramsCount, params, nullptr, nullptr), undefined);
    // Class and ClassName
    if (paramsCount < REGISTER_CONSTRUCTOR_NUM) {
        return undefined;
    }

    auto classConstructorNapi = params[0];
    auto classNameNapi = params[1];
    auto className = NapiUtils::GetStringFromValueUtf8(env, classNameNapi);
    if (className.empty() && NapiUtils::GetValueType(env, classConstructorNapi) != napi_function) {
        return undefined;
    }
    auto newName = URPC_CLASS_NAME_PREFIX + className;
    auto global = NapiUtils::GetGlobal(env);
    if (NapiUtils::GetValueType(env, global) == napi_undefined) {
        return undefined;
    }

    NapiUtils::SetNamedProperty(env, global, newName, classConstructorNapi);
    return undefined;
}

static void executeStubCreate([[maybe_unused]] napi_env env, void *data)
{
    auto stubCreateData = static_cast<StubCreateData *>(data);
    auto doConnect = [stubCreateData](urpc_config *urpcConfig) {
        Instance *instance = nullptr;
        Session *session = nullptr;
        std::lock_guard lock(g_mutex);
        if (g_urpcClient != nullptr &&
            g_urpcClient->session->GetStatus() != URPC_STATUS::CONNECT_SUCCESS) {
            delete g_urpcClient->session;
            g_urpcClient->session = nullptr;
            InstanceBuilder::Destroy(g_urpcClient->instance);
            g_urpcClient->instance = nullptr;
            g_urpcClient.reset();
            g_urpcClient = nullptr;
        }
        if (g_urpcClient == nullptr) {
            if (!urpcConfig->connection.certificatePath.empty() && !urpcConfig->tlsSwitch) {
                HiviewDFX::HiLog::Warn(LABEL,
                    "caPath not readable in app process, tls disabled: caPath=%{public}s errno=%{public}d "
                    "(shell can read but HAP sandbox may not; copy CA into app files dir)",
                    urpcConfig->connection.certificatePath.c_str(), GetUrpcCaPathAccessErrno());
            }
            HiviewDFX::HiLog::Info(LABEL,
                "stubCreate connect start: ip=%{public}s port=%{public}u tls=%{public}d(from caPath) "
                "host=%{public}s caPath=%{public}s",
                urpcConfig->connection.ip.c_str(), urpcConfig->connection.port,
                urpcConfig->tlsSwitch ? 1 : 0, urpcConfig->connection.hostName.c_str(),
                urpcConfig->connection.certificatePath.c_str());
            instance = InstanceBuilder::Create(urpcConfig);
            std::vector<IpPortProtocol> connectionList;
            connectionList.push_back(IpPortProtocol{
                .ip = urpcConfig->connection.ip,
                .port = urpcConfig->connection.port,
                .proto = URPC_PROTOCOL_URMA,
                .certificateFlags = urpcConfig->connection.certificateFlags,
                .hostName = urpcConfig->connection.hostName,
                .certificatePath = urpcConfig->connection.certificatePath,
            });
            session = instance->Connect(connectionList);
            if (session == nullptr) {
                HiviewDFX::HiLog::Error(LABEL,
                    "stubCreate connect failed: ip=%{public}s port=%{public}u tls=%{public}d(from caPath) "
                    "host=%{public}s caPath=%{public}s",
                    urpcConfig->connection.ip.c_str(), urpcConfig->connection.port,
                    urpcConfig->tlsSwitch ? 1 : 0, urpcConfig->connection.hostName.c_str(),
                    urpcConfig->connection.certificatePath.c_str());
                InstanceBuilder::Destroy(instance);
                stubCreateData->urpcStub = nullptr;
                return;
            }
            HiviewDFX::HiLog::Info(LABEL,
                "stubCreate connect success: ip=%{public}s port=%{public}u tls=%{public}d(from caPath)",
                urpcConfig->connection.ip.c_str(), urpcConfig->connection.port, urpcConfig->tlsSwitch ? 1 : 0);
            g_urpcClient = std::make_shared<UrpcClient>();
            g_urpcClient->instance = instance;
            g_urpcClient->session = session;
            g_urpcClient->refCount.store(0);
        } else {
            session = g_urpcClient->session;
        }
        g_urpcClient->refCount.fetch_add(1);
        auto urpcStub = std::make_shared<UrpcStub>();
        urpcStub->refCount.store(0);
        Stub *stub = new Stub();
        stub->SetSession(session);
        urpcStub->stub = stub;
        urpcStub->funcList = stubCreateData->funcList;
        urpcStub->funcSize = stubCreateData->funcSize;
        UrpcTransform::UrpcRegisterServiceInfo(stubCreateData->funcList, stubCreateData->funcSize);

        urpcStub->id = g_urpcStubId++;
        g_urpcStubMap.emplace(urpcStub->id, urpcStub);
        stubCreateData->urpcStub = urpcStub;
    };
    std::thread connectThread(doConnect, &stubCreateData->urpcConfig);
    connectThread.join();
}

static void completeStubCreate(napi_env env, [[maybe_unused]] napi_status status, void *data)
{
    auto stubCreateData = static_cast<StubCreateData *>(data);
    if (stubCreateData->asyncWork != nullptr) {
        napi_delete_async_work(env, stubCreateData->asyncWork);
        stubCreateData->asyncWork = nullptr;
    }
    if (stubCreateData->urpcStub == nullptr) {
        FreeFuncList(stubCreateData->funcList, stubCreateData->funcSize);
        stubCreateData->funcList = nullptr;
        stubCreateData->funcSize = 0;
        napi_reject_deferred(env, stubCreateData->deferred, CreateUrpcError(env, PARAMETER_ERROR));
    } else {
        napi_value urpcStubConstructor = NapiUtils::GetValueFromGlobal(env, URPC_STUB);
        napi_value argv[] = {NapiUtils::CreateUint32(env, stubCreateData->urpcStub->id)};
        napi_value urpcStubNapi =
            NapiUtils::NewInstance(env, urpcStubConstructor, sizeof(argv) / sizeof(argv[0]), argv);
        napi_resolve_deferred(env, stubCreateData->deferred, urpcStubNapi);
    }
    delete stubCreateData;
}

static napi_value StubCreate(napi_env env, napi_callback_info info)
{
    auto undefined = NapiUtils::GetUndefined(env);
    size_t paramsCount = STUB_CREATE_PARAM_NUM;
    napi_value params[STUB_CREATE_PARAM_NUM] = {nullptr};
    napi_get_cb_info(env, info, &paramsCount, params, nullptr, nullptr);
    if (paramsCount < STUB_CREATE_PARAM_NUM) {
        napi_throw_error(env, std::to_string(PARAMETER_ERROR).c_str(), GetErrorString(PARAMETER_ERROR).c_str());
        return undefined;
    }

    urpc_config urpcConfig = {};
    urpc_configNapiParser(urpcConfig).Parse(env, params[0]);
    auto funcListNapi = params[1];
    auto funcSize = NapiUtils::GetArrayLength(env, funcListNapi);
    if (funcSize == 0 || funcSize > MAX_FUNCTION_COUNT) {
        napi_throw_error(env, std::to_string(ERROR_CODE_FUNC_NAME_ERROR).c_str(),
            GetErrorString(ERROR_CODE_FUNC_NAME_ERROR).c_str());
        return undefined;
    }
    auto *funcVec = static_cast<UrpcFunctionInfo *>(calloc(funcSize, sizeof(UrpcFunctionInfo)));
    if (funcVec == nullptr) {
        napi_throw_error(env, std::to_string(ERROR_CODE_FUNC_NAME_ERROR).c_str(),
            GetErrorString(ERROR_CODE_FUNC_NAME_ERROR).c_str());
        return undefined;
    }
    for (uint32_t i = 0; i < funcSize; i++) {
        auto funcElem = NapiUtils::GetArrayElement(env, funcListNapi, i);
        auto funcName = NapiUtils::GetStringFromValueUtf8(env, funcElem);
        funcVec[i].name = static_cast<char *>(malloc(funcName.length() + 1));
        if (funcVec[i].name != nullptr &&
            strcpy_s(const_cast<char *>(funcVec[i].name), funcName.length() + 1, funcName.c_str()) == 0) {
            funcVec[i].functionID = i;
            continue;
        }

        FreeFuncList(funcVec, funcSize);
        napi_throw_error(env, std::to_string(ERROR_CODE_FUNC_NAME_ERROR).c_str(),
            GetErrorString(ERROR_CODE_FUNC_NAME_ERROR).c_str());
        return undefined;
    }

    auto stubCreateData = new StubCreateData;
    stubCreateData->funcList = funcVec;
    stubCreateData->funcSize = funcSize;
    stubCreateData->urpcConfig = urpcConfig;
    napi_value asyncName = NapiUtils::CreateStringUtf8(env, "stubCreate");
    napi_create_async_work(env, nullptr, asyncName, executeStubCreate, completeStubCreate,
                           static_cast<void *>(stubCreateData), &stubCreateData->asyncWork);
    napi_queue_async_work(env, stubCreateData->asyncWork);

    napi_value promise = nullptr;
    napi_create_promise(env, &stubCreateData->deferred, &promise);

    return promise;
}

static void CleanupCallData(CallData *callData)
{
    if (callData == nullptr) {
        return;
    }
    auto urpcStub = callData->urpcStub;
    NapiUtils::DeleteReference(callData->env, callData->ref);
    uint32_t prev = 0;
    if (urpcStub != nullptr) {
        prev = urpcStub->refCount.fetch_sub(1);
    }
    if (callData->reqBuf != nullptr) {
        free(callData->reqBuf);
        callData->reqBuf = nullptr;
    }
    delete callData;
    if (urpcStub != nullptr && prev == 1) {
        TryFinishPendingDestroy(urpcStub);
    }
}

static int32_t ReplyCallback(const uint8_t *buffer, uint32_t len, void *arg, int32_t requestId, int32_t status)
{
    Stub *stubObj = static_cast<Stub *>(arg);
    RequestCtx ctx = stubObj->GetCtxByRequestId(requestId);
    auto callData = static_cast<CallData *>(ctx.userCtx);
    if (callData == nullptr) {
        HiviewDFX::HiLog::Error(LABEL, "ReplyCallback: callData is null, requestId=%{public}d", requestId);
        return 0;
    }
    status = (status == URPC_RETURN_SUCCESS || status == URPC_RETURN_ERROR || status == URPC_RETURN_TIMEOUT ||
        status == URPC_RETURN_CANCEL || status == URPC_RETURN_DISCONNECT ||
        status == URPC_RETURN_LIMIT_REQ_NUMBER || status == URPC_RETURN_LIMIT_REQ_SIZE ||
        status == URPC_RETURN_RESUME_TRANSMIT_ERROR) ? status : URPC_RETURN_ERROR;
    uint8_t *bufferCopy = nullptr;
    if (status == URPC_RETURN_SUCCESS && buffer != nullptr && len > 0) {
        bufferCopy = static_cast<uint8_t *>(malloc(len));
        if (bufferCopy == nullptr) {
            HiviewDFX::HiLog::Error(LABEL, "ReplyCallback: alloc buffer copy failed");
            PostRejectAndCleanup(callData, ERROR_CODE_RETURN_ERROR);
            return 0;
        }
        if (memcpy_s(bufferCopy, len, buffer, len) != EOK) {
            free(bufferCopy);
            HiviewDFX::HiLog::Error(LABEL, "ReplyCallback: memcpy_s failed");
            PostRejectAndCleanup(callData, ERROR_CODE_RETURN_ERROR);
            return 0;
        }
    }
    if (callData->manager == nullptr) {
        HiviewDFX::HiLog::Error(LABEL, "ReplyCallback: manager is null, requestId=%{public}d", requestId);
        if (bufferCopy != nullptr) {
            free(bufferCopy);
        }
        PostRejectAndCleanup(callData, ERROR_CODE_RETURN_ERROR);
        return 0;
    }
    auto jsSafeHandler = [callData, bufferCopy, len, status] {
        if (status != URPC_RETURN_SUCCESS) {
            uint32_t errCode = ConvertErrorCode(status);
            napi_reject_deferred(callData->env, callData->deferred, CreateUrpcError(callData->env, errCode));
            CleanupCallData(callData);
            return;
        }

        napi_value value = NapiUtils::GetReference(callData->env, callData->ref);
        if (OHOS::NetStackExt::Flowbuf::Deserialize(callData->env, value, bufferCopy, len) != 0) {
            HiviewDFX::HiLog::Error(LABEL, "Deserialize error");
            napi_reject_deferred(callData->env, callData->deferred,
                CreateUrpcError(callData->env, ERROR_CODE_DESERIALIZE_ERROR));
        } else {
            napi_resolve_deferred(callData->env, callData->deferred, value);
        }
        if (bufferCopy != nullptr) {
            free(bufferCopy);
        }
        CleanupCallData(callData);
    };
    callData->manager->PostUvHandler(jsSafeHandler);
    return 0;
}

static napi_value Call(napi_env env, napi_callback_info info)
{
    auto undefined = NapiUtils::GetUndefined(env);
    size_t paramsCount = CALL_PARAM_NUM;
    napi_value params[CALL_PARAM_NUM] = {nullptr};
    napi_get_cb_info(env, info, &paramsCount, params, nullptr, nullptr);
    if (paramsCount < CALL_PARAM_NUM) {
        napi_throw_error(env, std::to_string(PARAMETER_ERROR).c_str(), GetErrorString(PARAMETER_ERROR).c_str());
        return undefined;
    }
    napi_deferred deferred = nullptr;
    napi_value promise = nullptr;
    napi_create_promise(env, &deferred, &promise);

    std::lock_guard lock(g_mutex);
    auto stubId = static_cast<uint32_t>(NapiUtils::GetInt32FromValue(env, params[0]));
    auto iter = g_urpcStubMap.find(stubId);
    if (iter == g_urpcStubMap.end()) {
        RejectDeferredSafe(env, deferred, ERROR_CODE_STUB_NOT_FOUND);
        napi_throw_error(env, std::to_string(ERROR_CODE_STUB_NOT_FOUND).c_str(),
                         GetErrorString(ERROR_CODE_STUB_NOT_FOUND).c_str());
        return undefined;
    }
    std::shared_ptr<UrpcStub> urpcStub = iter->second;
    if (urpcStub->pendingDestroy.load()) {
        RejectDeferredSafe(env, deferred, ERROR_CODE_STUB_NOT_FOUND);
        napi_throw_error(env, std::to_string(ERROR_CODE_STUB_NOT_FOUND).c_str(),
                         GetErrorString(ERROR_CODE_STUB_NOT_FOUND).c_str());
        return undefined;
    }
    auto funcNameNapi = params[1];
    std::string funcName = NapiUtils::GetStringFromValueUtf8(env, funcNameNapi);
    for (uint32_t i = 0; i < urpcStub->funcSize; i++) {
        if (urpcStub->funcList[i].name == funcName) {
            break;
        }
        if (i == urpcStub->funcSize - 1) {
            RejectDeferredSafe(env, deferred, PARAMETER_ERROR);
            napi_throw_error(env, std::to_string(PARAMETER_ERROR).c_str(),
                             GetErrorString(PARAMETER_ERROR).c_str());
            return undefined;
        }
    }
    auto requestValueNapi = params[2];
    auto returnValueNapi = params[3];
    auto callingConfigNapi = params[4];
    auto priority = NapiUtils::GetInt32Property(env, callingConfigNapi, "priority");
    (void)priority;

    auto callData = new CallData();
    callData->urpcStub = urpcStub;
    callData->manager = NapiManager::GetInstance(env);
    callData->env = env;
    callData->deferred = deferred;
    callData->ref = NapiUtils::CreateReference(env, returnValueNapi);
    UrpcSgl sgl = {.sge_num = 1};
    if (OHOS::NetStackExt::Flowbuf::Serialize(env, requestValueNapi, callData->reqBuf, sgl.sge[0].length) != 0) {
        NapiUtils::DeleteReference(env, callData->ref);
        delete callData;
        RejectDeferredSafe(env, deferred, ERROR_CODE_RETURN_ERROR);
        napi_throw_error(env, std::to_string(ERROR_CODE_RETURN_ERROR).c_str(),
            GetErrorString(ERROR_CODE_RETURN_ERROR).c_str());
        return undefined;
    }
    sgl.sge[0].addr = (uint64_t)callData->reqBuf;
    urpcStub->refCount.fetch_add(1);
    RequestCtx reqCtx = {.userCtx = callData};
    auto requestId = urpcStub->stub->CallbackRawCall(funcName, sgl, ReplyCallback, reqCtx);
    if (requestId < 0) {
        HiviewDFX::HiLog::Error(LABEL, "Call: CallbackRawCall failed, ret=%{public}d", requestId);
        // Avoid CleanupCallData here: it may take g_mutex via pending-destroy while we hold g_mutex.
        NapiUtils::DeleteReference(env, callData->ref);
        urpcStub->refCount.fetch_sub(1);
        if (callData->reqBuf != nullptr) {
            free(callData->reqBuf);
            callData->reqBuf = nullptr;
        }
        delete callData;
        uint32_t errCode = ConvertErrorCode(requestId);
        RejectDeferredSafe(env, deferred, errCode);
        napi_throw_error(env, std::to_string(errCode).c_str(), GetErrorString(errCode).c_str());
        return undefined;
    }

    napi_value urpcPromiseNapi = NapiUtils::CreateObject(env);
    napi_set_named_property(env, urpcPromiseNapi, "promise", promise);
    napi_set_named_property(env, urpcPromiseNapi, "callingId", NapiUtils::CreateInt32(env, requestId));
    return urpcPromiseNapi;
}

static napi_value Destroy(napi_env env, napi_callback_info info)
{
    auto undefined = NapiUtils::GetUndefined(env);
    size_t paramsCount = DESTROY_PARAM_NUM;
    napi_value params[DESTROY_PARAM_NUM] = {nullptr};
    napi_get_cb_info(env, info, &paramsCount, params, nullptr, nullptr);
    if (paramsCount < DESTROY_PARAM_NUM) {
        napi_throw_error(env, std::to_string(PARAMETER_ERROR).c_str(), GetErrorString(PARAMETER_ERROR).c_str());
        return undefined;
    }

    Stub *stubToCancel = nullptr;
    DestroyResources res;
    bool extracted = false;
    bool stillBusy = false;

    {
        std::lock_guard lock(g_mutex);
        auto stubId = static_cast<uint32_t>(NapiUtils::GetInt32FromValue(env, params[0]));
        auto iter = g_urpcStubMap.find(stubId);
        if (iter == g_urpcStubMap.end()) {
            napi_throw_error(env, std::to_string(ERROR_CODE_STUB_NOT_FOUND).c_str(),
                             GetErrorString(ERROR_CODE_STUB_NOT_FOUND).c_str());
            return undefined;
        }

        std::shared_ptr<UrpcStub> urpcStub = iter->second;
        if (urpcStub->refCount.load() != 0) {
            urpcStub->pendingDestroy.store(true);
            stubToCancel = urpcStub->stub;
            stillBusy = true;
        } else {
            ExtractStubDestroyResources(urpcStub, res);
            extracted = true;
        }
    }

    if (stubToCancel != nullptr) {
        stubToCancel->Cancel();
    }

    if (stillBusy) {
        std::lock_guard lock(g_mutex);
        auto stubId = static_cast<uint32_t>(NapiUtils::GetInt32FromValue(env, params[0]));
        auto iter = g_urpcStubMap.find(stubId);
        if (iter != g_urpcStubMap.end() && iter->second->refCount.load() == 0) {
            ExtractStubDestroyResources(iter->second, res);
            extracted = true;
            stillBusy = false;
        }
    }

    if (extracted) {
        ReleaseDestroyResources(res);
        return undefined;
    }

    napi_throw_error(env, std::to_string(ERROR_CODE_STUB_IN_USE).c_str(),
                     GetErrorString(ERROR_CODE_STUB_IN_USE).c_str());
    return undefined;
}

static napi_value Cancel(napi_env env, napi_callback_info info)
{
    auto undefined = NapiUtils::GetUndefined(env);
    size_t paramsCount = CANCEL_PARAM_NUM;
    napi_value params[CANCEL_PARAM_NUM] = {nullptr};
    napi_get_cb_info(env, info, &paramsCount, params, nullptr, nullptr);
    if (paramsCount < CANCEL_PARAM_NUM) {
        napi_throw_error(env, std::to_string(PARAMETER_ERROR).c_str(), GetErrorString(PARAMETER_ERROR).c_str());
        return undefined;
    }

    std::lock_guard lock(g_mutex);
    auto stubId = static_cast<uint32_t>(NapiUtils::GetInt32FromValue(env, params[0]));
    auto iter = g_urpcStubMap.find(stubId);
    if (iter == g_urpcStubMap.end()) {
        napi_throw_error(env, std::to_string(ERROR_CODE_CANCEL_STUB_NOT_FOUND).c_str(),
                         GetErrorString(ERROR_CODE_STUB_NOT_FOUND).c_str());
        return undefined;
    }
    std::shared_ptr<UrpcStub> urpcStub = iter->second;

    auto callingIdsNapi = params[1];
    auto callingIdSize = NapiUtils::GetArrayLength(env, callingIdsNapi);
    if (callingIdSize == 0) {
        urpcStub->stub->Cancel();
        return 0;
    }
    for (uint32_t i = 0; i < callingIdSize; i++) {
        auto callingId = NapiUtils::GetArrayElement(env, callingIdsNapi, i);
        urpcStub->stub->Cancel(NapiUtils::GetInt32FromValue(env, callingId));
    }

    return 0;
}

static napi_value InitModule(napi_env env, napi_value exports)
{
    HiviewDFX::HiLog::Info(LABEL, "URPC InitModule");
    napi_property_descriptor descriptors[] = {
        DECLARE_NAPI_FUNCTION("hasPermission", HasPermission),
        DECLARE_NAPI_FUNCTION("registerConstructor", RegisterConstructor),
        DECLARE_NAPI_FUNCTION("stubCreate", StubCreate),
        DECLARE_NAPI_FUNCTION("call", Call),
        DECLARE_NAPI_FUNCTION("destroy", Destroy),
        DECLARE_NAPI_FUNCTION("cancel", Cancel),
    };
    if (napi_define_properties(env, exports, sizeof(descriptors) / sizeof(descriptors[0]), descriptors) != napi_ok) {
        HiviewDFX::HiLog::Error(LABEL, "InitModule failed");
        return exports;
    }
    return exports;
}
} // namespace OHOS::NetStackExt::Urpc

static napi_module_with_js g_urpcModule = {
    .nm_version = 1,
    .nm_flags = 0,
    .nm_filename = nullptr,
    .nm_register_func = OHOS::NetStackExt::Urpc::InitModule,
    .nm_modname = "collaboration.urpc",
    .nm_priv = nullptr,
    .nm_get_abc_code = NAPI_collaboration_urpc_GetABCCode,
    .nm_get_js_code = NAPI_collaboration_urpc_GetJSCode,
};

#ifdef __cplusplus
extern "C"{
#endif

#undef LOG_DOMAIN
#undef LOG_TAG
#define LOG_DOMAIN 0xD0015B0
#define LOG_TAG "URPC_TAG"

__attribute__((constructor)) void RegisterUrpcModule(void)
{
    HILOG_INFO(LOG_CORE, "RegisterUrpcModule");
    napi_module_with_js_register(&g_urpcModule);
}

__attribute__((destructor)) void UnregisterUrpcModule()
{
    HILOG_INFO(LOG_CORE, "UnregisterUrpcModule");
}

#ifdef __cplusplus
}
#endif