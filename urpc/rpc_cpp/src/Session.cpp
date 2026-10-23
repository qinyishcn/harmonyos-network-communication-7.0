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

#include <chrono>
#include <arpa/inet.h>
#include "urpc.h"
#include "nstackx_log.h"
#include "nstackx_error.h"
#include "dcp_rpc_data.h"
#include "urpc_tool_func.h"
#include "command.h"
#include "id_map.h"

namespace Urpc {
using namespace std::chrono;
using std::this_thread::sleep_for;
using UrpcInternal::RawSyncRequestCmd;
using UrpcInternal::RawCallbackRequestCmd;

constexpr char TAG[] = "NSTACKX_URPC_SESSION";
constexpr size_t RETURN_CMD_QUEUE_MAX_SIZE = 10;
constexpr uint32_t MAX_NETSTAT_LIST_LEN = 60;
constexpr uint32_t SLEEP_MILLSECONDES = 100;
constexpr int32_t REPORTING_INTERVAL = 1000;
constexpr uint8_t REPORT_TYPE_CONNECTED = 3;
constexpr uint8_t REPORT_TYPE_DISCONNECTED = 4;
constexpr int32_t CONNECT_INTERVAL = 500;

static void InitClientIpInfo(UrpcIpInfo &info, const Urpc::IpPortProtocol &connection,
    std::vector<std::string> &localIp, const ConfigCallback &cfCb)
{
    (void)localIp;
    (void)cfCb;
    info.remoteAddr[0] = const_cast<char *>(connection.ip.c_str());
    info.remoteIpLen[0] = static_cast<uint32_t>(connection.ip.size());
    info.remotePort[0] = connection.port;
    info.remoteIpNum = 1;
    return;
}

static void InitServerIpInfo(UrpcIpInfo &info, const Urpc::IpPortProtocol &connection)
{
    info.localAddr[0] = const_cast<char *>(connection.ip.c_str());
    info.localIpLen[0] = static_cast<uint32_t>(connection.ip.size());
    info.localPort[0] = connection.port;
    info.localIpNum = 1;
}

static void InitIpInfo(UrpcIpInfo &info, const Urpc::IpPortProtocol &connection,
    std::vector<std::string> &localIp, bool isConnect, const ConfigCallback &cfCb)
{
    info.cellularIndex = -1;
    if (isConnect) {
        InitClientIpInfo(info, connection, localIp, cfCb);
    } else {
        InitServerIpInfo(info, connection);
    }
    info.remoteId = connection.port;
}

static void InitConnectInfo(UrpcConnectInfo &info, const Urpc::IpPortProtocol &connection,
    const ConfigCallback &cfCb, const ConnectCallback &callBack, std::vector<std::string> &localIp, bool isConnect)
{
    info.protocol = connection.proto;
    InitIpInfo(info.ipInfo, connection, localIp, isConnect, cfCb);
    info.callBack = callBack;
    info.proofInfo.flags = connection.certificateFlags;
    info.proofInfo.host = const_cast<char *>(connection.hostName.c_str());
    info.proofInfo.hostLen = static_cast<uint32_t>(connection.hostName.size());
    info.proofInfo.certPath = const_cast<char *>(connection.certificatePath.c_str());
    info.proofInfo.certPathLen = static_cast<uint32_t>(connection.certificatePath.size());
    info.proofInfo.keyPath = const_cast<char *>(connection.keyPath.c_str());
    info.proofInfo.keyPathLen = static_cast<uint32_t>(connection.keyPath.size());
}

static bool CheckConnectionOk(const Urpc::IpPortProtocol &connection)
{
    struct in_addr addr;
    if (inet_pton(AF_INET, connection.ip.c_str(), static_cast<void *>(&addr)) != 1) {
        LOGE(TAG, "invalid ip address.");
        return false;
    }
    return true;
}

Session::Session(urpc_config *config)
{
    if (config == nullptr) {
        LOGE(TAG, "invalid input. failed to construct the session.");
        return;
    }
    m_connection = config->connection;
    m_urpcMode = config->mode;
    m_reconnectTime = config->reconnectTime;
    m_retransSwitch = config->retransSwitch;
    m_sessionCallback.OnConnected = config->sessionCallback.OnConnected;
    m_sessionCallback.OnDisconnected = config->sessionCallback.OnDisconnected;
    m_sessionCallback.OnProofVerify = config->sessionCallback.OnProofVerify;
    m_connectCallback.onConnected = OnConnected;
    m_connectCallback.onDisconnected = OnDisconnected;
    m_connectCallback.onProofVerify = OnProofVerify;
    m_connectCallback.arg = this;
    m_configCallback = config->configCallback;
    m_tlsSwitch = config->tlsSwitch;

    (void)UrpcRegisterNetstatCallback(UrpcNotifyNetstatInfo, (void *)this);
    return;
}

Session::~Session()
{
    std::lock_guard<std::mutex> lck(m_destructorMutex);
    m_isReconnectAble = false;
    while (m_isReconnecting) {
        sleep_for(milliseconds(1));
    }

    if (m_workerThread != nullptr) {
        m_workerThreadSwitch = false;
        m_workerThread->join();
        delete m_workerThread;
        m_workerThread = nullptr;
    }

    if (m_cellularThread != nullptr) {
        m_cellularThread->join();
        delete m_cellularThread;
        m_cellularThread = nullptr;
    }

    (void)Close();
    UrpcUnRegisterNetstatCallback();
    std::lock_guard<std::mutex> lck2(m_workerMutex);
    std::lock_guard<std::recursive_mutex> lck3(m_cmdQueueMutex);
    std::lock_guard<std::recursive_mutex> lck4(m_cmdDataMutex);
}

int32_t Session::Listen()
{
    int ret;
    // Start listening
    if (m_listenId != 0) {
        LOGE(TAG, "listen failed, duplicate listen.");
        return NSTACKX_EFAILED;
    }
    if (!CheckConnectionOk(m_connection)) {
        return NSTACKX_EFAILED;
    }
    UrpcConnectInfo info = {};
    std::lock_guard<std::mutex> lck(m_localIpMutex);
    InitConnectInfo(info, m_connection, m_configCallback, m_connectCallback, m_localIp, false);
    info.tlsSwitch = m_tlsSwitch;
    SetStatus(URPC_STATUS::LISTEN_START);
    ret = DComputeListen(&info);
    if (ret <= 0) {
        LOGE(TAG, "listen failed");
        SetStatus(URPC_STATUS::ERROR);
        return NSTACKX_EFAILED;
    }
    SetStatus(URPC_STATUS::LISTEN_SUCCESS);
    m_listenId = ret;
    LOGI(TAG, "server success listen fd %d", m_listenId);
    return NSTACKX_EOK;
}

void Session::SetAffinity(const std::vector<IpPortProtocol> &AffinityList, const SysNetInfo &net)
{
    std::lock_guard<std::mutex> lck(m_affinityEatListMutex);
    m_affinityEatList.clear();
    // Only the Eat protocol connection in the affinity list is retained.
    for (auto i : AffinityList) {
        if (i.proto == URPC_PROTOCOL_URMA) {
            m_affinityEatList.emplace_back(i);
        }
    }
    m_sysNet = net;
}

#ifdef BUILD_WITH_UNITRANS
bool Session::IsSysNetChange()
{
    if (m_configCallback.OnQuerySysNetInfo == nullptr) {
        return false;
    }
    SysNetInfo temp = {};
    if (m_configCallback.OnQuerySysNetInfo(&temp) != 0) {
        return false;
    }
    (void)UrpcNotifySysNetInfo(&temp);
    if (temp.mobileConnected < 0 && temp.wifiConnected < 0) {
        LOGE(TAG, "system network is unavailable.");
        return false;
    }
    if (!IsEqual(m_sysNet, temp)) {
        LOGI(TAG, "system network is change.");
        m_sysNet = temp;
        return true;
    }
    return false;
}
#else
bool Session::IsSysNetChange()
{
    return false;
}
#endif

#ifdef BUILD_WITH_UNITRANS
int32_t Session::Connect()
{
    if (m_isReconnecting) {
        return NSTACKX_EFAILED;
    }
    LOGI(TAG, "session connect");
    std::lock_guard<std::mutex> lck(m_affinityEatListMutex);
    if (IsSysNetChange() && m_connection.proto != URPC_PROTOCOL_URMA && !m_affinityEatList.empty()) {
        SetDisconnectedAble(false);
        if (InternalConnect(m_affinityEatList) == NSTACKX_EOK) {
            SetDisconnectedAble(true);
            return NSTACKX_EOK;
        }
        SetDisconnectedAble(true);
    }
    return Connect(m_connection);
}
#else
int32_t Session::Connect()
{
    if (m_isReconnecting) {
        return NSTACKX_EFAILED;
    }
    (void)IsSysNetChange();
    return Connect(m_connection);
}
#endif

int32_t Session::Connect(const IpPortProtocol &connection)
{
    if (m_isReconnecting) {
        LOGE(TAG, "session is reconnecting now");
        return NSTACKX_EFAILED;
    }
    std::vector<IpPortProtocol> connectionList = {connection};
    return InternalConnect(connectionList);
}

int32_t Session::Connect(const std::vector<IpPortProtocol> &connectionList)
{
    if (m_isReconnecting) {
        return NSTACKX_EFAILED;
    }
    return InternalConnect(connectionList);
}

bool Session::IsConnectOk()
{
    std::lock_guard<std::recursive_mutex> lck(m_connectDataMapMutex);
    for (auto it : m_connectDataMap) {
        if (it.second.status == URPC_STATUS::CONNECT_SUCCESS) {
            return true;
        }
    }
    return false;
}

bool Session::IsConnectDataMapEmpty()
{
    std::lock_guard<std::recursive_mutex> lck(m_connectDataMapMutex);
    return m_connectDataMap.empty();
}

bool Session::IsMultiConnection()
{
    return UrpcIsMultiConnection();
}

bool Session::IsAllConnectionFailed()
{
    std::lock_guard<std::recursive_mutex> lck(m_connectDataMapMutex);
    for (auto it : m_connectDataMap) {
        if (it.second.status != URPC_STATUS::ERROR) {
            return false;
        }
    }
    return true;
}

int32_t Session::GetSuccessOneAndClean(IpPortProtocol &connection, std::vector<int32_t> &cleanList)
{
    std::lock_guard<std::recursive_mutex> lck(m_connectDataMapMutex);
    int32_t sessionId = -1;
    for (auto it : m_connectDataMap) {
        if (sessionId == -1 && it.second.status == URPC_STATUS::CONNECT_SUCCESS) {
            sessionId = it.first;
            connection = it.second.connection;
        } else {
            if (it.second.cellularThread != nullptr) {
                it.second.cellularThread->join();
                delete it.second.cellularThread;
            }
            cleanList.emplace_back(it.first);
        }
    }
    m_connectDataMap.clear();
    return sessionId;
}

void Session::ConnectByConnection(const IpPortProtocol &connection)
{
    if (!CheckConnectionOk(connection)) {
        return;
    }
    UrpcConnectInfo info = {};
    std::lock_guard<std::mutex> lck(m_localIpMutex);
    InitConnectInfo(info, connection, m_configCallback, m_connectCallback, m_localIp, true);
    info.tlsSwitch = m_tlsSwitch;

    {
        std::lock_guard<std::recursive_mutex> lck1(m_connectDataMapMutex);
        int32_t ret = DComputeConnect(&info);
        if (ret <= 0) {
            LOGE(TAG, "DComputeConnect failed, ret:%d", ret);
        } else {
            if (m_connectDataMap.find(ret) == m_connectDataMap.end()) {
                m_connectDataMap[ret].status = URPC_STATUS::CONNECT_START;
                m_connectDataMap[ret].connection = connection;
                m_connectDataMap[ret].cellularThread = nullptr;
            }
        }
    }
}

int32_t Session::InternalConnect(const std::vector<IpPortProtocol> &connectionList)
{
    if (connectionList.empty()) {
        LOGE(TAG, "connection list is empty.");
        return NSTACKX_EFAILED;
    }
    LOGI(TAG, "connection list size: %d", connectionList.size());
    SetStatus(URPC_STATUS::CONNECT_START);
    steady_clock::time_point start = steady_clock::now();
    steady_clock::time_point lastConnectStart = steady_clock::now();
    uint32_t connectPtr = 0;
    uint32_t coefficient = connectionList[0].proto == URPC_PROTOCOL_TCP ? connectionList.size() : 1;
    while (true) {
        uint32_t elapsed = (uint32_t)GetDurationInMs(start);
        if (elapsed > (SLEEP_TIME_MAX * coefficient)) {
            LOGE(TAG, "connect failed: timeout after %u ms", elapsed);
            break;
        }
        if (IsConnectOk()) {
            break;
        }
        if (connectPtr < connectionList.size()) {
            if (connectPtr == 0 || (uint32_t)GetDurationInMs(lastConnectStart) > CONNECT_INTERVAL ||
                IsConnectDataMapEmpty() || IsAllConnectionFailed()) {
                ConnectByConnection(connectionList[connectPtr]);
                connectPtr++;
                lastConnectStart = steady_clock::now();
            }
        } else {
            if (IsConnectDataMapEmpty()) {
                LOGE(TAG, "connect data map is empty.");
                break;
            }
            if (IsAllConnectionFailed()) {
                LOGE(TAG, "all connections failed.");
                break;
            }
        }
        sleep_for(milliseconds(1));
    }
    std::vector<int32_t> closeList;
    int32_t sessionId = GetSuccessOneAndClean(m_connection, closeList);
    for (auto it : closeList) {
        (void)DComputeClose(it);
    }
    if (sessionId < 0) {
        SetStatus(URPC_STATUS::ERROR);
        return NSTACKX_EFAILED;
    }
    std::lock_guard<std::mutex> lck(m_sessionIdListMutex);
    m_sessionIdList.emplace_back(sessionId);
    UrpcSetFileRetransSwitch(m_retransSwitch);
    m_isReconnectAble = true;
    LOGI(TAG, "connect success sessionId %d proto %d isMultipath %u flag %u", sessionId, m_connection.proto,
        m_connection.isMultipath, m_connection.certificateFlags);
    return NSTACKX_EOK;
}

void Session::SetStatus(URPC_STATUS status)
{
    std::lock_guard<std::mutex> lck(m_statusMutex);
    m_status = status;
}

bool Session::SetCloseStatus()
{
    std::lock_guard<std::mutex> lck(m_statusMutex);
    if (m_status == URPC_STATUS::CLOSE_START) {
        return false;
    }
    m_status = URPC_STATUS::CLOSE_START;
    return true;
}

int32_t Session::Close()
{
    m_isReconnectAble = false;
    while (m_isReconnecting) {
        sleep_for(milliseconds(1));
    }

    if (!SetCloseStatus()) {
        while (GetStatus() != URPC_STATUS::INIT) {
            sleep_for(milliseconds(SLEEP_MILLSECONDES));
        }
        return NSTACKX_EOK;
    }

    std::vector<int32_t> sessionIds;
    int32_t listenId = 0;
    URPC_MODE urpcMode = m_urpcMode;
    {
        std::lock_guard<std::mutex> lck(m_sessionIdListMutex);
        if (m_listenId == 0 && m_sessionIdList.size() == 0) {
            SetStatus(URPC_STATUS::INIT);
            return NSTACKX_EOK;
        }
        if (m_sessionId != 0) {
            m_sessionId = 0;
        }
        sessionIds = m_sessionIdList;
        m_sessionIdList.clear();
        listenId = m_listenId;
        m_listenId = 0;
    }

    for (int32_t sessionId : sessionIds) {
        if (DComputeClose(sessionId) != 0) {
            LOGE(TAG, "close connect sessionId %d failed", sessionId);
            SetStatus(URPC_STATUS::ERROR);
            return NSTACKX_EFAILED;
        }
    }

    if (urpcMode == URPC_MODE_CLIENT) {
        SetStatus(URPC_STATUS::INIT);
        return NSTACKX_EOK;
    }

    if (listenId != 0) {
        if (DComputeClose(listenId) != 0) {
            LOGE(TAG, "server close listen fd %d failed.", listenId);
            SetStatus(URPC_STATUS::ERROR);
            return NSTACKX_EFAILED;
        }
        LOGI(TAG, "server success close listan fd %d.", listenId);
    }

    SetStatus(URPC_STATUS::INIT);
    return NSTACKX_EOK;
}

URPC_STATUS Session::GetStatus()
{
    std::lock_guard<std::mutex> lck(m_statusMutex);
    if (m_isReconnecting && m_status != URPC_STATUS::CONNECT_SUCCESS) {
        return URPC_STATUS::RECONNECTING;
    }
    return m_status;
}

int32_t Session::GetSessionId()
{
    return m_sessionId;
}

int32_t Session::GetNetStatList(std::vector<UrpcNetStat> &netstatList)
{
    std::lock_guard<std::mutex> lck(m_netStatListMutex);
    if (m_netStatList.empty()) {
        return NSTACKX_EFAILED;
    }
    netstatList.clear();
    for (UrpcNetStat netstat : m_netStatList) {
        netstatList.emplace_back(netstat);
    }
    return NSTACKX_EOK;
}

IpPortProtocol Session::GetConnection()
{
    return m_connection;
}

SessionCallback Session::GetCallback()
{
    return m_sessionCallback;
}

int32_t Session::OnConnected(int32_t sessionId, int32_t result, void *arg)
{
    Session *session = (Session *)arg;
    if (session->m_urpcMode == URPC_MODE_SERVER) {
        LOGI(TAG, "on connected sessionId %d result %d", sessionId, result);
        return NSTACKX_EOK;
    }

    std::lock_guard<std::recursive_mutex> lck(session->m_connectDataMapMutex);
    if (session->IsConnectOk()) {
        LOGI(TAG, "on connected sessionId %d result %d", sessionId, result);
        return NSTACKX_EOK;
    }

    bool isNeedCallBack = false;
    if (session->m_connectDataMap.find(sessionId) != session->m_connectDataMap.end()) {
        session->m_connectDataMap[sessionId].status = URPC_STATUS::CONNECT_SUCCESS;
        session->m_sessionId = sessionId;
        if (session->m_cellularThread != nullptr) {
            session->m_cellularThread->join();
            delete session->m_cellularThread;
        }
        session->m_cellularThread = session->m_connectDataMap[sessionId].cellularThread;
        session->SetStatus(URPC_STATUS::CONNECT_SUCCESS);
        isNeedCallBack = true;
    } else {
        LOGE(TAG, "can not find connect data by sessionId %d", sessionId);
    }

    LOGI(TAG, "on connected sessionId %d result %d", sessionId, result);
    if (isNeedCallBack && session->m_sessionCallback.OnConnected && session->m_isReconnecting == false) {
        return session->m_sessionCallback.OnConnected(sessionId, result);
    }
    return NSTACKX_EOK;
}

void Session::Reconnect(int32_t sessionId, int32_t errorCode, Session *session)
{
    (void)pthread_setname_np(pthread_self(), "urpc_reconnect");
    LOGI(TAG, "create a reconnect thread.");
    bool isReconnected = false;
    steady_clock::time_point start = steady_clock::now();
    if (!session->m_retransSwitch) {
        session->DisconnectReport(sessionId);
    }

    if (DComputeClose(sessionId) != 0) {
        LOGE(TAG, "close connect sessionId %d failed", sessionId);
    }
    (void)session->m_reconnectTimes++;
    std::vector<IpPortProtocol> connectionList = {session->m_connection};
    while (GetDurationInMs(start) < session->m_reconnectTime) {
        if (session->GetStatus() == URPC_STATUS::CLOSE_START || session->GetStatus() == URPC_STATUS::INIT) {
            LOGI(TAG, "reconnect aborted because session is closing");
            session->m_isReconnecting = false;
            return;
        }
        int32_t ret = NSTACKX_EFAILED;
        sleep_for(seconds(1));
        if (session->GetStatus() == URPC_STATUS::CLOSE_START || session->GetStatus() == URPC_STATUS::INIT) {
            LOGI(TAG, "reconnect aborted because session is closing");
            session->m_isReconnecting = false;
            return;
        }
#ifdef BUILD_WITH_UNITRANS
        std::lock_guard<std::mutex> lck(session->m_affinityEatListMutex);
        if (session->IsSysNetChange() && session->m_connection.proto != URPC_PROTOCOL_URMA &&
            !session->m_affinityEatList.empty()) {
            ret = session->InternalConnect(session->m_affinityEatList);
        } else {
            ret = session->InternalConnect(connectionList);
        }
#else
        ret = session->InternalConnect(connectionList);
#endif
        if (ret == NSTACKX_EOK) {
            isReconnected = true;
            LOGI(TAG, "urpc reconnect success");
            break;
        }
    }
    if (isReconnected == false) {
        LOGI(TAG, "urpc reconnect failed");
        session->SetStatus(URPC_STATUS::ERROR);
        if (session->m_retransSwitch) {
            session->DisconnectReport(sessionId);
        }
        session->m_isReconnecting = false;
        if (session->m_sessionCallback.OnDisconnected) {
            session->m_sessionCallback.OnDisconnected(sessionId, errorCode);
        }
        return;
    }
    session->m_isReconnecting = false;
    return;
}

int32_t Session::OnDisconnected(int32_t sessionId, int32_t errorCode, void *arg)
{
    Session *session = (Session *)arg;
    if (session->GetStatus() == URPC_STATUS::CLOSE_START || session->GetStatus() == URPC_STATUS::INIT) {
        return NSTACKX_EOK;
    }
    if (session->m_isReconnectAble.exchange(false) == true && session->m_urpcMode != URPC_MODE_SERVER) {
        session->m_isReconnecting = true;
        session->SetStatus(URPC_STATUS::ERROR);
        session->m_sessionId = 0;
        std::thread handleThread(Reconnect, sessionId, errorCode, session);
        handleThread.detach();
        return NSTACKX_EOK;
    }
    if (session->m_urpcMode != URPC_MODE_SERVER) {
        std::lock_guard<std::recursive_mutex> lck(session->m_connectDataMapMutex);
        if (session->m_connectDataMap.find(sessionId) != session->m_connectDataMap.end()) {
            session->m_connectDataMap[sessionId].status = URPC_STATUS::ERROR;
        } else {
            if (!session->m_connectDataMap.empty()) {
                LOGE(TAG, "can not find connect data by sessionId %d", sessionId);
            }
        }
    }
    session->m_disconnectedData.first = sessionId;
    session->m_disconnectedData.second = errorCode;
    LOGI(TAG, "on disconnected sessionId %d errorCode %d", sessionId, errorCode);
    if (session->m_isReconnecting == false && session->m_isDisconnectedAble) {
        session->SetStatus(URPC_STATUS::ERROR);
        session->m_sessionId = 0;
        if (session->m_urpcMode != URPC_MODE_SERVER) {
            session->DisconnectReport(sessionId);
        }
        if (session->m_sessionCallback.OnDisconnected) {
            return session->m_sessionCallback.OnDisconnected(sessionId, errorCode);
        }
    }
    return NSTACKX_EOK;
}

void Session::DisconnectReport(int32_t sessionId)
{
    std::lock_guard<std::recursive_mutex> lck2(m_cmdQueueMutex);
    std::lock_guard<std::recursive_mutex> lck3(m_cmdDataMutex);
    (void)UrpcResolveDisconnectBySid(sessionId);
    ReportAndCleanAll(URPC_RETURN_DISCONNECT);
}

#ifdef BUILD_WITH_UNITRANS
bool Session::OnProofVerify(UrpcProofVerify *proofVerify, void *arg)
{
    Session *session = (Session *)arg;
    if (session->m_sessionCallback.OnProofVerify) {
        return session->m_sessionCallback.OnProofVerify(proofVerify);
    }
    return true;
}
#else
bool Session::OnProofVerify(UrpcProofVerify *proofVerify, void *arg)
{
    (void)proofVerify;
    (void)arg;
    return true;
}
#endif

void Session::SetDisconnectedAble(bool able)
{
    m_isDisconnectedAble = able;
}

void Session::CallOnDisconnected()
{
    if (m_sessionCallback.OnDisconnected) {
        (void)m_sessionCallback.OnDisconnected(m_disconnectedData.first, m_disconnectedData.second);
    }
}

int32_t Session::GetLastSessionId()
{
    std::lock_guard<std::mutex> lck(m_sessionIdListMutex);
    if (m_sessionIdList.empty()) {
        LOGE(TAG, "session id list is empty.");
        return 0;
    }
    int32_t ret = m_sessionIdList.back();
    return ret;
}

bool checkReportType(uint8_t reportType)
{
    return !(reportType == REPORT_TYPE_CONNECTED || reportType == REPORT_TYPE_DISCONNECTED);
}

void Session::UrpcNotifyNetstatInfo(UrpcNetStat *netStat, void *arg)
{
    Session *session = (Session *)arg;
    std::lock_guard<std::mutex> lck(session->m_netStatListMutex);
    if (!session->m_netStatList.empty() && GetDurationInMs(session->m_lastNetStatTime) < REPORTING_INTERVAL &&
        checkReportType(netStat->reportType)) {
        return;
    }
    session->m_lastNetStatTime = steady_clock::now();
    UrpcNetStat stat = *netStat;
    stat.reconnectTimes = session->m_reconnectTimes;
    stat.retransTimes = session->m_retransTimes;
    session->m_netStatList.emplace_back(stat);
    if (session->m_netStatList.size() > MAX_NETSTAT_LIST_LEN) {
        session->m_netStatList.pop_front();
    }
}

void Session::AddRetransTimes()
{
    (void)m_retransTimes++;
}

void Session::CreateWorkerThread()
{
    std::lock_guard<std::mutex> lck(m_destructorMutex);
    if (m_workerThread == nullptr) {
        m_workerThreadSwitch = true;
        m_workerThread = new std::thread(WorkerThread, this);
    }
}

std::mutex &Session::GetWorkerLock()
{
    return m_workerMutex;
}

RequestCtx Session::GetCtxByCmdId(int32_t cmdId)
{
    std::lock_guard<std::recursive_mutex> lck(m_cmdDataMutex);
    RequestCtx ctx = {};
    if (m_cmdDataMap.find(cmdId) != m_cmdDataMap.end()) {
        std::shared_ptr<RawCallbackRequestCmd> cmd =
            std::dynamic_pointer_cast<RawCallbackRequestCmd>(m_cmdDataMap[cmdId]->cmd);
        ctx = cmd->m_ctx;
    }
    return ctx;
}

int32_t Session::AddCmd(int32_t stubId, std::shared_ptr<Command> cmd)
{
    std::lock_guard<std::recursive_mutex> lck(m_cmdQueueMutex);
    std::lock_guard<std::recursive_mutex> lck2(m_cmdDataMutex);
    CreateWorkerThread();
    std::shared_ptr<CmdData> data = std::make_shared<CmdData>();
    // Gets the iterator that points to the end.
    m_cmdQueue.push_back(cmd);
    data->cmdIt = m_cmdQueue.end();
    (void)data->cmdIt--;
    data->cmd = cmd;
    data->status = CMD_STATUS::INIT;

    (void)m_stubIdToCmdIdMap[stubId].insert(cmd->GetCmdId());
    m_cmdDataMap[cmd->GetCmdId()] = data;
    return cmd->GetCmdId();
}

std::shared_ptr<Command> Session::GetCmd()
{
    std::lock_guard<std::recursive_mutex> lck(m_cmdQueueMutex);
    std::lock_guard<std::recursive_mutex> lck2(m_cmdDataMutex);
    std::shared_ptr<Command> cmd;
    if (m_cmdQueue.empty() || m_retransCmdQueue.size() > RETURN_CMD_QUEUE_MAX_SIZE) {
        return cmd;
    }
    cmd = m_cmdQueue.front();
    m_cmdQueue.pop_front();
    m_cmdDataMap[cmd->GetCmdId()]->status = CMD_STATUS::EXECUTING;
    return cmd;
}

void Session::AddRetransCmd(std::shared_ptr<Command> cmd)
{
    std::lock_guard<std::recursive_mutex> lck(m_cmdQueueMutex);
    std::lock_guard<std::recursive_mutex> lck2(m_cmdDataMutex);
    if (m_cmdDataMap.find(cmd->GetCmdId()) == m_cmdDataMap.end()) {
        return;
    }
    std::shared_ptr<CmdData> data = m_cmdDataMap[cmd->GetCmdId()];
    m_retransCmdQueue.push_back(cmd);
    data->cmdIt = m_retransCmdQueue.end();
    (void)data->cmdIt--;
    data->status = CMD_STATUS::EXECUTED;
}

void Session::CleanByCmdId(int32_t cmdId)
{
    std::lock_guard<std::recursive_mutex> lck(m_cmdQueueMutex);
    std::lock_guard<std::recursive_mutex> lck2(m_cmdDataMutex);
    if (m_cmdDataMap.find(cmdId) == m_cmdDataMap.end()) {
        return;
    }
    std::shared_ptr<CmdData> data = m_cmdDataMap[cmdId];
    std::shared_ptr<RawCallbackRequestCmd> cmd = std::dynamic_pointer_cast<RawCallbackRequestCmd>(data->cmd);
    int32_t requestId = -1;
    if (UrpcInternal::IdMap::GetRequestIdByCmdId(cmdId, requestId) == NSTACKX_EOK) {
        UrpcInternal::IdMap::EraseResumeDataByRequestId(requestId);
    }
    UrpcInternal::IdMap::EraseByCmdId(cmdId);
    (void)m_stubIdToCmdIdMap[cmd->m_stubId].erase(cmdId);
    (void)m_cmdDataMap.erase(cmdId);
    if (data->status == CMD_STATUS::INIT) {
        (void)m_cmdQueue.erase(data->cmdIt);
    } else if (data->status == CMD_STATUS::EXECUTED) {
        (void)m_retransCmdQueue.erase(data->cmdIt);
    }
}

void Session::ReportAndCleanAll(int32_t errCode)
{
    std::lock_guard<std::recursive_mutex> lck(m_cmdQueueMutex);
    std::lock_guard<std::recursive_mutex> lck2(m_cmdDataMutex);
    for (auto i : m_cmdDataMap) {
        if (!IsCmdReplied(i.first)) {
            i.second->cmd->ErrorProcess(errCode);
        }
        UrpcInternal::IdMap::EraseByCmdId(i.first);
    }
    m_cmdQueue.clear();
    m_retransCmdQueue.clear();
    m_stubIdToCmdIdMap.clear();
    m_cmdDataMap.clear();
    LOGI(TAG, "report and clean all cmd");
}

// Add the cmd to be retransmitted to the queue header.
void Session::SpliceRetransCmdToQueue()
{
    std::lock_guard<std::recursive_mutex> lck(m_cmdQueueMutex);
    std::lock_guard<std::recursive_mutex> lck2(m_cmdDataMutex);
    for (auto it = m_retransCmdQueue.begin(); it != m_retransCmdQueue.end(); it++) {
        if (m_cmdDataMap.find(it->get()->GetCmdId()) == m_cmdDataMap.end()) {
            LOGE(TAG, "splice cmdId %d failed", it->get()->GetCmdId());
            m_retransCmdQueue.erase(it);
            continue;
        }
        (void)it->get()->Reset();
        m_cmdDataMap[it->get()->GetCmdId()]->status = CMD_STATUS::INIT;
    }
    if (m_retransCmdQueue.empty()) {
        LOGE(TAG, "splice retrans cmd queue is zero.");
        return;
    }
    m_cmdQueue.splice(m_cmdQueue.begin(), m_retransCmdQueue);
    LOGI(TAG, "splice success. cmd queue size %d", m_cmdQueue.size());
}

std::shared_ptr<Command> Session::GetCmdByRequestId(int32_t requestId)
{
    std::lock_guard<std::recursive_mutex> lck(m_cmdDataMutex);
    std::shared_ptr<Command> cmd;
    int32_t cmdId = 0;
    if (UrpcInternal::IdMap::GetCmdIdByRequestId(requestId, cmdId) != NSTACKX_EOK) {
        return cmd;
    }
    if (m_cmdDataMap.find(cmdId) == m_cmdDataMap.end()) {
        LOGE(TAG, "Can not find cmd by cmdId %d.", cmdId);
        return cmd;
    }
    std::shared_ptr<CmdData> data = m_cmdDataMap[cmdId];
    // Ensure that only one callback is reported for a cmdId.
    if (!data->isReply) {
        data->isReply = true;
        cmd = data->cmd;
    }
    return cmd;
}

bool Session::IsCmdReplied(int32_t cmdId)
{
    std::lock_guard<std::recursive_mutex> lck(m_cmdDataMutex);
    if (m_cmdDataMap.find(cmdId) == m_cmdDataMap.end()) {
        return true;
    }
    bool ret = true;
    std::shared_ptr<CmdData> data = m_cmdDataMap[cmdId];
    if (!data->isReply) {
        data->isReply = true;
        ret = false;
    }
    return ret;
}

int32_t Session::UnlockCancelByCmdId(int32_t cmdId)
{
    if (m_cmdDataMap.find(cmdId) == m_cmdDataMap.end()) {
        return NSTACKX_EOK;
    }
    std::shared_ptr<CmdData> data = m_cmdDataMap[cmdId];
    if (data->status == CMD_STATUS::INIT || data->status == CMD_STATUS::EXECUTING) {
        if (!IsCmdReplied(cmdId)) {
            data->cmd->ErrorProcess(URPC_RETURN_CANCEL);
        }
        CleanByCmdId(cmdId);
    } else if (data->status == CMD_STATUS::EXECUTED) {
        int32_t requestId = -1;
        (void)UrpcInternal::IdMap::GetRequestIdByCmdId(cmdId, requestId);
        if (UrpcCancelRequestId(GetLastSessionId(), requestId) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
        CleanByCmdId(cmdId);
    }
    return NSTACKX_EOK;
}

int32_t Session::CancelByStubId(int32_t stubId)
{
    std::lock_guard<std::recursive_mutex> lck2(m_cmdQueueMutex);
    std::lock_guard<std::recursive_mutex> lck3(m_cmdDataMutex);
    if (m_stubIdToCmdIdMap.find(stubId) == m_stubIdToCmdIdMap.end()) {
        return NSTACKX_EOK;
    }
    std::unordered_set<int32_t> cmdIdList = m_stubIdToCmdIdMap[stubId];
    for (int32_t cmdId : cmdIdList) {
        if (UnlockCancelByCmdId(cmdId) != NSTACKX_EOK) {
            return NSTACKX_EFAILED;
        }
    }
    return NSTACKX_EOK;
}

int32_t Session::CancelByCmdId(int32_t cmdId)
{
    std::lock_guard<std::recursive_mutex> lck2(m_cmdQueueMutex);
    std::lock_guard<std::recursive_mutex> lck3(m_cmdDataMutex);
    return UnlockCancelByCmdId(cmdId);
}

void Session::WorkerThread(Session *session)
{
    (void)pthread_setname_np(pthread_self(), "urpc_worker");
    int64_t reconnectTimes = session->m_reconnectTimes;
    while (session->m_workerThreadSwitch) {
        std::unique_lock<std::mutex> lck(session->m_workerMutex);
        std::shared_ptr<Command> cmd;
        if (session->GetStatus() == URPC_STATUS::CONNECT_SUCCESS) {
            if (session->m_retransSwitch && (reconnectTimes < session->m_reconnectTimes)) {
                LOGI(TAG, "retransmission occurs.");
                reconnectTimes = session->m_reconnectTimes;
                session->SpliceRetransCmdToQueue();
            }
        }
        cmd = session->GetCmd();
        lck.unlock();
        if (cmd) {
            if (cmd->Execute() == NSTACKX_EOK || session->GetStatus() != URPC_STATUS::CONNECT_SUCCESS) {
                session->AddRetransCmd(cmd);
            } else {
                session->CleanByCmdId(cmd->GetCmdId());
            }
        } else {
            sleep_for(milliseconds(SLEEP_MILLSECONDES));
        }
    }
}
}
