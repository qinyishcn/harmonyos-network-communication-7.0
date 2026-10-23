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

#include <algorithm>
#include <cstring>
#include "urpc.h"
#include "securec.h"
#include "nstackx_log.h"
#include "nstackx_error.h"
#include "dcp_rpc_data.h"
#include "urpc_tool_func.h"
#include "id_map.h"
#ifdef OHOS_DEBUG
constexpr int32_t URPC_HILOG_DOMAINID = 0xD0015B0;
constexpr size_t MODULE_NAME_LEN = 128;
#ifdef __cplusplus
extern "C" {
#endif
#include <hilog/log.h>
int HiLogPrintArgs(const LogType type, const LogLevel level, const unsigned int domain, const char *tag,
    const char *fmt, va_list ap);
#ifdef __cplusplus
}
#endif
#endif

namespace Urpc {
constexpr char TAG[]  = "NSTACKX_URPC_INSTANCE";
constexpr uint32_t MAX_CONNECTION_LIST_SIZE = 10;
constexpr int32_t HANDLE_SWITCH_OPEN = 1;
constexpr int32_t HANDLE_SWITCH_CLOSE = 0;
bool g_retransSwitch = 0;

bool IsRetransSwitchOn()
{
    return g_retransSwitch;
}

#ifdef OHOS_DEBUG
static uint32_t UrpcLogLevelTransfer(uint32_t logLevel)
{
    switch (logLevel) {
        case NSTACKX_LOG_LEVEL_FATAL:
            return LOG_FATAL;
        case NSTACKX_LOG_LEVEL_ERROR:
            return LOG_ERROR;
        case NSTACKX_LOG_LEVEL_WARNING:
            return LOG_WARN;
        case NSTACKX_LOG_LEVEL_INFO:
            return LOG_INFO;
        case NSTACKX_LOG_LEVEL_DEBUG:
            return LOG_DEBUG;
        default:
            return LOG_INFO;
    }
}

std::string AdaptHilog(const char *format)
{
    std::string hilogFMT = format;
    for (auto pos = hilogFMT.find('%'); pos != hilogFMT.npos; pos = hilogFMT.find('%', pos + 1)) {
        hilogFMT.replace(pos, 1, "%{public}");
    }
    return hilogFMT;
}

void UrpcLogCallbackImpl(const char *moduleName, uint32_t logLevel, const char *format, ...)
{
    const char *tag = moduleName;
    uint32_t prio = UrpcLogLevelTransfer(logLevel);
    va_list args;

    if (tag == NULL || strnlen(tag, MODULE_NAME_LEN) == 0) {
        tag = NSTACKX_DEFAULT_TAG;
    }

    va_start(args, format);

    (void)HiLogPrintArgs(LOG_APP, (LogLevel)prio, URPC_HILOG_DOMAINID, tag, AdaptHilog(format).c_str(), args);

    va_end(args);
}
#endif

static void PrintConfig(urpc_config *config)
{
    LOGI(TAG, "urpc mode: %s", ((config->mode == URPC_MODE_CLIENT) ? "client" : "server"));
    LOGI(TAG, "urpc thread model: %s", ((config->model == URPC_THREAD_MODEL_TICK) ? "tick" : "thread pool"));
    LOGI(TAG, "urpc retrans switch : %s.", (config->retransSwitch ? "on" : "off"));
    LOGI(TAG, "urpc reconnect time : %d.", config->reconnectTime);
    LOGI(TAG, "urpc tls switch : %s.", (config->tlsSwitch ? "on" : "off"));
}

static void TickHandlersLoop(int32_t *handleSwitch)
{
    (void)pthread_setname_np(pthread_self(), "urpc_handle");
    LOGI(TAG, "create a handle thread.");
    while (*handleSwitch) {
        (void)DComputeTickHandlers();
    }
    LOGI(TAG, "handle thread stopped.");
}

Instance::Instance(urpc_config *config)
{
    // init urpc_config
    m_handleSwitch = new int32_t();
    m_config = *config;
    g_retransSwitch = config->retransSwitch;
}
Instance::~Instance()
{
    if (m_config.mode == URPC_MODE_SERVER || m_config.mode == URPC_MODE_SERVER_CLIENT) {
        // stop handle thread
        if (m_handleThread != nullptr && m_config.model == URPC_THREAD_MODEL_TICK) {
            *m_handleSwitch = HANDLE_SWITCH_CLOSE;
            m_handleThread->join();
            delete m_handleThread;
        }

        if (m_session != nullptr) {
            delete m_session;
        }
    }
    delete m_handleSwitch;
}

static std::vector<std::vector<IpPortProtocol>> DetachConnection(const std::vector<IpPortProtocol> &connectionList)
{
    std::vector<std::vector<IpPortProtocol>> connectionListArray;
    std::vector<IpPortProtocol> eatConnectionList;
    std::vector<IpPortProtocol> tcpConnectionList;
    for (auto i : connectionList) {
        if (i.proto == URPC_PROTOCOL_URMA) {
            eatConnectionList.emplace_back(i);
        } else if (i.proto == URPC_PROTOCOL_TCP) {
            tcpConnectionList.emplace_back(i);
        }
    }
    if (!eatConnectionList.empty()) {
        connectionListArray.emplace_back(eatConnectionList);
    }
    if (!tcpConnectionList.empty()) {
        connectionListArray.emplace_back(tcpConnectionList);
    }
    return connectionListArray;
}

bool Instance::ConnectByListArray(Session *session,
    const std::vector<std::vector<IpPortProtocol>> &connectionListArray)
{
    for (auto i : connectionListArray) {
        if (session->Connect(i) == 0) {
            return true;
        }
    }
    return false;
}

bool Instance::IsNetworkAlive()
{
    if (m_config.configCallback.OnQuerySysNetInfo == nullptr) {
        return true;
    }
    SysNetInfo temp = {};
    if (m_config.configCallback.OnQuerySysNetInfo(&temp) != 0) {
        return true;
    }
    if (temp.mobileConnected < 0 && temp.wifiConnected < 0) {
        LOGE(TAG, "system network is unavailable.");
        return false;
    }
    if (!IsEqual(temp, m_initialSysNetInfo) && !m_affinityList.empty()) {
        LOGI(TAG, "system network is change.");
        m_isSysNetChange = true;
    }
    m_initialSysNetInfo = temp;
    (void)UrpcNotifySysNetInfo(&temp);
    return true;
}

static bool FindAndEraseTarget(std::vector<IpPortProtocol> &list, const IpPortProtocol &target)
{
    auto it = std::find(list.begin(), list.end(), target);
    return it != list.end();
}

#ifdef BUILD_WITH_UNITRANS
static std::vector<std::vector<IpPortProtocol>> GetAffinityListArray(
    std::vector<IpPortProtocol> &connectionList, std::vector<IpPortProtocol> &affinityList, bool isSysNetChange)
{
    std::vector<std::vector<IpPortProtocol>> array;
    if (affinityList[0].proto != URPC_PROTOCOL_URMA && isSysNetChange) {
        std::stable_sort(affinityList.begin(), affinityList.end());
        for (auto target : affinityList) {
            if (FindAndEraseTarget(connectionList, target)) {
                std::vector<IpPortProtocol> temp = {target};
                array.emplace_back(temp);
            }
        }
    } else {
        if (FindAndEraseTarget(connectionList, affinityList[0])) {
            std::vector<IpPortProtocol> temp = {affinityList[0]};
            array.emplace_back(temp);
        }
    }
    return array;
}
#else
static std::vector<std::vector<IpPortProtocol>> GetAffinityListArray(
    std::vector<IpPortProtocol> &connectionList, std::vector<IpPortProtocol> &affinityList, bool isSysNetChange)
{
    (void)isSysNetChange;
    std::vector<std::vector<IpPortProtocol>> array;
    if (FindAndEraseTarget(connectionList, affinityList[0])) {
        std::vector<IpPortProtocol> temp = {affinityList[0]};
        array.emplace_back(temp);
    }
    return array;
}
#endif

std::vector<std::vector<IpPortProtocol>> Instance::GetConnectionListArray(std::vector<IpPortProtocol> connectionList)
{
    std::vector<std::vector<IpPortProtocol>> connectionListArray;
    if (!m_affinityList.empty()) {
        std::vector<std::vector<IpPortProtocol>> temp =
            GetAffinityListArray(connectionList, m_affinityList, m_isSysNetChange);
        (void)connectionListArray.insert(connectionListArray.end(), temp.begin(), temp.end());
        m_isSysNetChange = false;
    }
    std::vector<std::vector<IpPortProtocol>> temp = DetachConnection(connectionList);
    (void)connectionListArray.insert(connectionListArray.end(), temp.begin(), temp.end());
    return connectionListArray;
}

void Instance::SetAffinity(const std::vector<IpPortProtocol> &connectionList, const IpPortProtocol &successConnection)
{
    m_affinityList.clear();
    m_affinityList.emplace_back(successConnection);
    for (auto i : connectionList) {
        if (i.ip == successConnection.ip && i.port == successConnection.port && i.proto != successConnection.proto) {
            m_affinityList.emplace_back(i);
        }
    }
}

Session *Instance::Connect(std::vector<IpPortProtocol> connectionList)
{
    if (m_config.mode != URPC_MODE_CLIENT && m_config.mode != URPC_MODE_SERVER_CLIENT) {
        LOGE(TAG, "incorrect mode.");
        return nullptr;
    } else if (connectionList.size() > MAX_CONNECTION_LIST_SIZE) {
        LOGE(TAG, "connection list is too big.");
        return nullptr;
    }
    bool networkAlive = IsNetworkAlive();
    bool isSuccess = false;
    urpc_config config = m_config;
    config.mode = URPC_MODE_CLIENT;
    Session *clientSession = new Session(&config);
    clientSession->SetDisconnectedAble(false);
    LOGI(TAG, "connection list size: %d", connectionList.size());
    if (ConnectByListArray(clientSession, GetConnectionListArray(connectionList))) {
        isSuccess = true;
    }
    std::vector<IpPortProtocol> dnKeeperList;
    if (!isSuccess && m_config.configCallback.OnQueryDnKeeper != nullptr && networkAlive &&
        m_config.configCallback.OnQueryDnKeeper(&dnKeeperList) == 0) {
        if (ConnectByListArray(clientSession, DetachConnection(dnKeeperList))) {
            isSuccess = true;
        }
    }
    clientSession->SetDisconnectedAble(true);
    if (isSuccess) {
        SetAffinity(connectionList, clientSession->GetConnection());
        clientSession->SetAffinity(m_affinityList, m_initialSysNetInfo);
        LOGI(TAG, "connect Success.");
        return clientSession;
    } else {
        clientSession->CallOnDisconnected();
        delete clientSession;
        LOGE(TAG, "[TLS-DIAG] connect failed, check NSTACKX_RPC_TCP_ADAPTER and URPC_TAG logs");
        return nullptr;
    }
}

Session *Instance::GetSession()
{
    return m_session;
}

URPC_STATUS Instance::GetSessionStatus()
{
    if (m_config.mode != URPC_MODE_CLIENT && m_session != nullptr) {
        return m_session->GetStatus();
    }
    LOGE(TAG, "get session status failed");
    return URPC_STATUS::ERROR;
}

void Instance::SetLogLevel(int32_t level)
{
    int32_t levelTemp = NSTACKX_LOG_LEVEL_INFO;
    switch (level) {
        case URPC_LOG_LEVEL_FATAL:
            levelTemp = NSTACKX_LOG_LEVEL_FATAL;
            break;
        case URPC_LOG_LEVEL_ERROR:
            levelTemp = NSTACKX_LOG_LEVEL_ERROR;
            break;
        case URPC_LOG_LEVEL_WARNING:
            levelTemp = NSTACKX_LOG_LEVEL_WARNING;
            break;
        case URPC_LOG_LEVEL_INFO:
            levelTemp = NSTACKX_LOG_LEVEL_INFO;
            break;
        case URPC_LOG_LEVEL_DEBUG:
            levelTemp = NSTACKX_LOG_LEVEL_DEBUG;
            break;
        default:
            levelTemp = NSTACKX_LOG_LEVEL_INFO;
            break;
    }
    ::SetLogLevel(levelTemp);
}

int32_t Instance::Init()
{
    if (m_config.mode == URPC_MODE_SERVER || m_config.mode == URPC_MODE_SERVER_CLIENT) {
        // create server session
        urpc_config config = m_config;
        config.mode = URPC_MODE_SERVER;
        m_session = new Session(&config);
        int32_t ret = m_session->Listen();
        if (ret != 0) {
            LOGI(TAG, "Instance init failed.");
            return ret;
        }

        // start handle thread
        if (m_handleThread == nullptr && m_config.model == URPC_THREAD_MODEL_TICK) {
            *m_handleSwitch = HANDLE_SWITCH_OPEN;
            m_handleThread = new std::thread(TickHandlersLoop, m_handleSwitch);
        }
    }
    if (m_config.mode == URPC_MODE_CLIENT || m_config.mode == URPC_MODE_SERVER_CLIENT) {
        UrpcSetFileRetransSwitch(m_config.retransSwitch);
        if (m_config.tlsSwitch) {
            UrpcTlsSwitch(1);
        } else {
            UrpcTlsSwitch(0);
        }
    }
    LOGI(TAG, "Instance init success.");
    return NSTACKX_EOK;
}

Instance *InstanceBuilder::Create(urpc_config *config)
{
#ifdef OHOS_DEBUG
    SetLogLevel(URPC_LOG_LEVEL_INFO);
    UrpcRegisterLogCallback(UrpcLogCallbackImpl);
#endif

    if (config == nullptr) {
        LOGE(TAG, "invalid input");
        return nullptr;
    }
    PrintConfig(config);
    Instance *instance = new Instance(config);
    if (instance->Init() != 0) {
        delete instance;
        return nullptr;
    }

    LOGI(TAG, "Instance create success.");
    return instance;
}

void InstanceBuilder::Destroy(Instance *instance)
{
    if (instance == nullptr) {
        return;
    }

    delete instance;
    UrpcResourceDestroy();
    UrpcInternal::IdMap::CleanIdMap();
    LOGI(TAG, "Instance destroy success.");
}
}
