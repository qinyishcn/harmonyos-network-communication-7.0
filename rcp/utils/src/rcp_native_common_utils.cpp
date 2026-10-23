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
#include <arpa/inet.h>
#include <cerrno>
#include <fstream>
#include <regex>
#include <string>
#include <syscall.h>
#include <unistd.h>
#include <vector>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <chrono>
#include <thread>
#include <trace_events.h>
#include <dlfcn.h>
#include <unordered_map>

#include "rcp_native_log.h"
#include "securec.h"
#include "curl/curl.h"
#include "network_security_config.h"
#include "net_manager_constants.h"

#include "rcp_native_common_utils.h"
#ifdef ENABLE_FFRT_IF_NOT_SDK
#include "ffrt.h"
#endif

namespace OHOS::NetStackExt::CommonUtils {
static constexpr const uint16_t DEFAULT_HTTP_PORT = 80;
static constexpr const uint16_t DEFAULT_HTTPS_PORT = 443;
static constexpr const char *PATH_SEP = "/";
static constexpr const char *REMOTE_COMMUNICATION_KIT = "Remote Communication Kit";
static constexpr const char *RCP_EXTERNAL_DEPS_SO_PATH = "librcp_external_deps.z.so";
static constexpr size_t MAX_PORT_LENGTH = 5; // length of 65536
static constexpr size_t PORT_BASE = 10;
const std::regex IP_PATTERN{
    "((2([0-4]\\d|5[0-5])|1\\d\\d|[1-9]\\d|\\d)\\.){3}(2([0-4]\\d|5[0-5])|1\\d\\d|[1-9]\\d|\\d)"};
const std::regex IP_MASK_PATTERN{
    "((2([0-4]\\d|5[0-5])|1\\d\\d|[1-9]\\d|\\d)\\.){3}(2([0-4]\\d|5[0-5])|1\\d\\d|[1-9]\\d|\\d)/"
    "(3[0-2]|[1-2]\\d|\\d)"};
const std::regex IPV6_PATTERN{"([\\da-fA-F]{0,4}:){2,7}([\\da-fA-F]{0,4})"};
const std::regex IPV6_MASK_PATTERN{"([\\da-fA-F]{0,4}:){2,7}([\\da-fA-F]{0,4})/(1[0-2][0-8]|[1-9]\\d|[1-9])"};
static constexpr size_t MAX_DISPLAY_NUM = 2;
constexpr const int32_t INET_OPTION_SUC = 1;
constexpr const int INVALID_IP_TYPE = -1;
const std::regex SINGLE_PARAM_REGEX{R"(^ [a-zA-Z][^,\s]*=(?:\"(?:[^\"\\]|\\.)*\"|[^,\s]+)$)"};
const std::regex SCHEME_REGEX{R"(^[a-zA-Z][^=,\s]*$)"};
const std::regex AUTH_FORMAT{R"(^[a-zA-Z][^=,\s]*(?:\s+.*)?(?:\s*,\s*[a-zA-Z][^,\s]*(?:\s+.*)?)*$)"};
static constexpr char QUOTES_CHAR = '"';
static constexpr size_t QUOTES_LEN = 2;
using IsDebugModeForSelfClass = bool (*)();

SecureData::SecureData(size_t length, char c) : data(length, c) {}

SecureData::SecureData(const char *secureData, size_t length) : data(secureData, length) {}

SecureData::SecureData(const char *secureData) : data(secureData) {}

SecureData::~SecureData()
{
    // Clear Data, to keep the memory safe
    if (memset_s(data.data(), data.capacity(), 0, data.capacity()) != EOK) {
        RCP_LOGD("SecureData memset failed");
    }
}

SecureData::SecureData(const SecureData &secureData) = default;

SecureData &SecureData::operator=(const SecureData &secureData)
{
    if (memset_s(data.data(), data.capacity(), 0, data.capacity()) != EOK) {
        RCP_LOGD("SecureData memset failed");
    }
    data = secureData.data;
    return *this;
}

void SecureData::Swap(SecureData &secureData) noexcept
{
    data.swap(secureData.data);
}

bool SecureData::Empty() const
{
    return data.empty();
}

std::vector<std::string> Split(const std::string &str, const std::string &sep)
{
    std::string s = str;
    std::vector<std::string> res;
    while (!s.empty()) {
        auto pos = s.find(sep);
        if (pos == std::string::npos) {
            res.emplace_back(s);
            break;
        }
        res.emplace_back(s.substr(0, pos));
        s = s.substr(pos + sep.size());
    }
    return res;
}

std::string Strip(const std::string &str, char ch)
{
    int64_t i = 0;
    while (static_cast<size_t>(i) < str.size() && str[i] == ch) {
        ++i;
    }
    int64_t j = static_cast<int64_t>(str.size()) - 1;
    while (j > 0 && str[j] == ch) {
        --j;
    }
    if (i >= 0 && static_cast<size_t>(i) < str.size() && j >= 0 && static_cast<size_t>(j) < str.size() &&
        j - i + 1 > 0) {
        return str.substr(i, j - i + 1);
    }
    return "";
}

std::string ToLower(const std::string &s)
{
    std::string res = s;
    std::transform(res.begin(), res.end(), res.begin(), tolower);
    return res;
}

bool HasInternetPermissionInternal()
{
    int testSock = socket(AF_INET, SOCK_STREAM, 0);
    if (testSock < 0 && errno == EPERM) {
        RCP_LOGE("make tcp testSock failed errno is %{public}d %{public}s", errno, strerror(errno));
        return false;
    }
    CommonUtils::FdsanSetOwnerTag(testSock);
    if (testSock > 0) {
        if (CommonUtils::FdsanCloseWithTag(testSock) < 0) {
            RCP_LOGE("fdsan close test socket: %{public}d error, errno: %{public}d", testSock, errno);
        }
    }
    return true;
}

bool HasInternetPermission()
{
    static bool permission = HasInternetPermissionInternal();
    return permission;
}

bool StartWith(const std::string &str, const std::string &prefix)
{
    if (str.length() < prefix.length()) {
        return false;
    }
    return str.compare(0, prefix.length(), prefix) == 0;
}

bool IsCleartextCfgByNetComponent(const std::string &kitName)
{
    bool isCleartextCfg = false;
    const auto ret =
        NetManagerStandard::NetworkSecurityConfig::GetInstance().IsCleartextCfgByComponent(kitName, isCleartextCfg);
    if (ret != NetManagerStandard::NETMANAGER_SUCCESS) {
        RCP_LOGE("IsCleartextCfgByNetComponent failed %{public}d", ret);
    }
    return isCleartextCfg;
}

bool IsCleartextCfgByRcpComponent()
{
    static bool hasCleartextCfg = IsCleartextCfgByNetComponent(REMOTE_COMMUNICATION_KIT);
    return hasCleartextCfg;
}

bool IsCleartextPermittedByUrl(const std::string &url)
{
    bool isCleartextPermittedByHostName = true;
    if (!StartWith(url, "http://")) {
        return isCleartextPermittedByHostName;
    }

    if (!IsCleartextCfgByRcpComponent()) {
        return isCleartextPermittedByHostName;
    }

    const auto hostName = GetHostnameFromURL(url);
    auto ret = NetManagerStandard::NetworkSecurityConfig::GetInstance().IsCleartextPermitted(
        hostName, isCleartextPermittedByHostName);
    if (ret != NetManagerStandard::NETMANAGER_SUCCESS) {
        RCP_LOGE("IsCleartextPermittedByUrl failed %{public}d", ret);
    }
    return isCleartextPermittedByHostName;
}

bool EndsWith(const std::string &str, const std::string &suffix)
{
    if (str.length() < suffix.length()) {
        return false;
    }
    return str.compare(str.length() - suffix.length(), suffix.length(), suffix) == 0;
}

bool IsRegexValid(const std::string &regex)
{
    if (regex.empty()) {
        return false;
    }
    return std::regex_match(regex, std::regex("^[a-zA-Z0-9\\-_\\.*]+$"));
}

std::string ReplaceCharacters(const std::string &input)
{
    std::string output;
    for (auto c : input) {
        if (c == '.') {
            output.append("\\").append(".");
        } else if (c == '*') {
            output.append(".").append("*");
        } else {
            output += c;
        }
    }
    return output;
}

bool IsMatch(const std::string &str, const std::string &patternStr)
{
    if (patternStr.empty()) {
        return false;
    }
    if (patternStr == "*") {
        return true;
    }
    if (!IsRegexValid(patternStr)) {
        RCP_LOGD("Invalid pattern string: %{public}s", patternStr.c_str());
        return patternStr == str;
    }
    std::regex pattern(ReplaceCharacters(patternStr));
    bool isMatch = !patternStr.empty() && std::regex_match(str, pattern);
    if (isMatch) {
        RCP_LOGD("Match patternStr: %{public}s", patternStr.c_str());
    }
    return isMatch;
}

uint16_t GetPortFromUrl(std::string url)
{
    std::replace(url.begin(), url.end(), '\\', '/');
    bool isHttps = url.find("https://") != std::string::npos;
    bool isHttp = url.find("http://") != std::string::npos;

    std::string delimiter = "://";
    auto prefix = url.find(delimiter);
    auto posStart = prefix;
    if (posStart != std::string::npos) {
        posStart += delimiter.length();
    } else {
        posStart = 0;
    }
    auto portPos = url.find(':', posStart);
    if (portPos == std::string::npos) {
        return isHttps ? DEFAULT_HTTPS_PORT : (isHttp ? DEFAULT_HTTP_PORT : 0);
    }
    auto posEnd = std::min<decltype(posStart)>({portPos, url.find('/', posStart), url.find('?', posStart)});
    if (posEnd != portPos) {
        return isHttps ? DEFAULT_HTTPS_PORT : (isHttp ? DEFAULT_HTTP_PORT : 0);
    }
    char number[MAX_PORT_LENGTH + 1] = {};
    size_t index = 0;
    for (size_t i = portPos + 1; i < url.length(); ++i) {
        if (!std::isdigit(url[i])) { // end of port
            if (url[i] != '/' && url[i] != '?') {
                return 0; // invalid
            }
            break;
        }
        if (index >= MAX_PORT_LENGTH) { // met the max length of port, but the character is still digit, invalid!
            return 0;
        }
        number[index] = url[i];
        ++index;
    }
    if (index == 0) {
        return 0;
    }
    char *end = nullptr;
    return static_cast<uint16_t>(strtol(number, &end, PORT_BASE));
}

std::string GetHostnameFromURL(std::string url)
{
    std::replace(url.begin(), url.end(), '\\', '/');
    std::string delimiter = "://";
    auto posStart = url.find(delimiter);
    if (posStart != std::string::npos) {
        posStart += delimiter.length();
    } else {
        posStart = 0;
    }
    auto posEnd =
        std::min<decltype(posStart)>({url.find(':', posStart), url.find('/', posStart), url.find('?', posStart)});
    if (posEnd != std::string::npos) {
        return url.substr(posStart, posEnd - posStart);
    }
    return url.substr(posStart);
}

std::string DebugConfig::MakeDebugEvent(std::string event, const std::string &url)
{
    if (!IsDebugMode()) {
        RCP_LOGD("MakeDebugEvent is non-debug mode");
        return event;
    }
    const auto baseUrlVec = Split(url, "?");
    std::string baseUrl = url;
    if (!baseUrlVec.empty()) {
        baseUrl = baseUrlVec[0];
    }
    std::string debugEvent = event;
    debugEvent.append(Rcp::TraceEvents::SEPARATOR);
    debugEvent.append(baseUrl);
    return debugEvent;
}

bool DebugConfig::IsDebugMode()
{
    static bool isDebugMode = FetchDebugMode();
    return isDebugMode;
}

bool DebugConfig::FetchDebugMode()
{
    void *libHandle = dlopen(RCP_EXTERNAL_DEPS_SO_PATH, RTLD_NOW);
    if (!libHandle) {
        const char *err = dlerror();
        RCP_LOGE("FetchDebugMode apipolicy so dlopen failed: %{public}s", err ? err : "unknown");
        return false;
    }
    const auto func = (IsDebugModeForSelfClass)(dlsym(libHandle, "IsDebugModeForSelf"));
    if (func == nullptr) {
        const char *err = dlerror();
        RCP_LOGE("FetchDebugMode dlsym GetBundleInfoForSelf failed, reason: %{public}s", err ? err : "unknown");
        dlclose(libHandle);
        return false;
    }
    const bool res = func();
    RCP_LOGD("FetchDebugMode %{public}s", res ? "true" : "false");
    dlclose(libHandle);
    return res;
}

bool IsHostNameExcluded(const std::string &url, const std::list<std::string> &exclusions)
{
    std::string hostName = GetHostnameFromURL(url);
    auto matcher = [&hostName](const std::string &exclusion) { return IsMatch(hostName, exclusion); };
    return std::any_of(exclusions.begin(), exclusions.end(), matcher);
}

void ParseUrlStr(const std::string &urlStr, std::string &host, uint16_t &port)
{
    host = GetHostnameFromURL(urlStr);
    port = GetPortFromUrl(urlStr);
}

bool IsUnReserved(unsigned char in)
{
    if ((in >= '0' && in <= '9') || (in >= 'a' && in <= 'z') || (in >= 'A' && in <= 'Z')) {
        return true;
    }
    switch (in) {
        case '-':
        case '.':
        case '_':
        case '~':
            return true;
        default:
            break;
    }
    return false;
}

std::string EncodeUrlParam(const std::string &str)
{
    std::string encodeOut;
    size_t length = strlen(str.c_str());
    for (size_t i = 0; i < length; ++i) {
        auto c = static_cast<uint8_t>(str.c_str()[i]);
        if (IsUnReserved(c)) {
            encodeOut += static_cast<char>(c);
        } else {
            char encoded[sizeof(uint32_t)] = {}; // sizeof(uint3_t) == 4, strlen("%20") + 1 == 4
            (void)sprintf_s(encoded, sizeof(encoded), "%%%02X", c);
            encodeOut += encoded;
        }
    }
    return encodeOut;
}

bool PathExists(const std::string &path)
{
    std::error_code error;
    std::filesystem::path filepath(path);
    return std::filesystem::exists(filepath, error);
}

std::string SimplifyPath(const std::string &path)
{
    std::vector<std::string> names = Split(path, PATH_SEP);
    std::vector<std::string> stack;
    for (const auto &name : names) {
        if (name == "..") {
            if (!stack.empty()) {
                stack.pop_back();
            }
        } else if (!name.empty() && name != ".") {
            stack.emplace_back(name);
        }
    }
    std::string ans;
    if (stack.empty()) {
        return ans;
    }
    for (const auto &name : stack) {
        ans += PATH_SEP + name;
    }
    return ans;
}

bool CreateParentDirectoryInternal(const std::filesystem::path &path)
{
    auto absolutePath = PathResolve(path);
    std::error_code error;
    std::vector<std::filesystem::path> pathList;
    std::filesystem::path tempPath(absolutePath);
    while (!tempPath.empty() && tempPath != PATH_SEP) {
        pathList.emplace_back(tempPath);
        tempPath = tempPath.parent_path();
    }
    pathList.emplace_back(tempPath);

    std::reverse(pathList.begin(), pathList.end());
    for (const auto &p : pathList) {
        if (!std::filesystem::exists(p, error)) {
            std::filesystem::create_directory(p, error);
            if (!std::filesystem::exists(p, error) || !std::filesystem::is_directory(p, error)) {
                RCP_LOGE("%{public}s can not be created error: %{public}s", p.c_str(), error.message().c_str());
                return false;
            }
        }
    }
    return true;
}

bool CreateParentDirectory(const std::filesystem::path &filepath)
{
    std::error_code error;
    if (std::filesystem::is_directory(filepath.parent_path(), error)) {
        RCP_LOGD("Path %{public}s is directory", filepath.parent_path().c_str());
        return true;
    }
    return CreateParentDirectoryInternal(filepath.parent_path());
}

std::string PathResolve(const std::string &path)
{
    std::error_code error;
    auto res = std::filesystem::absolute(path, error);
    return error ? "" : SimplifyPath(res.c_str());
}

uint64_t GetCurrentThreadId()
{
#ifdef ENABLE_FFRT_IF_NOT_SDK
    auto tid = static_cast<uint64_t>(ffrt_this_task_get_id());
#else
    uint64_t tid = 0;
#endif
    if (tid == 0) {
        tid = static_cast<uint64_t>(syscall(SYS_gettid));
    }
    return tid;
}

void MaskIpv4(std::string &maskedResult)
{
    int maxDisplayNum = MAX_DISPLAY_NUM;
    for (char &i : maskedResult) {
        if (i == '/') {
            break;
        }
        if (maxDisplayNum > 0) {
            if (i == '.') {
                maxDisplayNum--;
            }
        } else {
            if (i != '.') {
                i = '*';
            }
        }
    }
}

void MaskIpv6(std::string &maskedResult)
{
    size_t colonCount = 0;
    for (char &i : maskedResult) {
        if (i == '/') {
            break;
        }
        if (i == ':') {
            colonCount++;
        }
        if (colonCount >= MAX_DISPLAY_NUM) { // An legal ipv6 address has at least 2 ':'.
            if (i != ':' && i != '/') {
                i = '*';
            }
        }
    }
}

int DetectIPType(const std::string &ip)
{
    if (ip.empty()) {
        return INVALID_IP_TYPE;
    }
    if (IsValidIPV4(ip)) {
        return AF_INET;
    }
    if (IsValidIPV6(ip)) {
        return AF_INET6;
    }
    return INVALID_IP_TYPE;
}

bool IsValidIPV4(const std::string &ip)
{
    return IsValidIP(ip, AF_INET);
}

bool IsValidIPV6(const std::string &ip)
{
    return IsValidIP(ip, AF_INET6);
}

bool IsValidIP(const std::string &ip, int af)
{
    if (ip.empty()) {
        return false;
    }
    if (af == AF_INET6) {
        in6_addr addr{};
        return inet_pton(af, ip.c_str(), reinterpret_cast<void *>(&addr)) == INET_OPTION_SUC;
    } else {
        in_addr addr{};
        return inet_pton(af, ip.c_str(), reinterpret_cast<void *>(&addr)) == INET_OPTION_SUC;
    }
}

std::string ToAnonymousIp(const std::string &input, bool plain)
{
    if (plain) {
        return input;
    }
    std::string maskedResult = input;
    // Mask ipv4 address.
    if (std::regex_match(maskedResult, IP_PATTERN) || std::regex_match(maskedResult, IP_MASK_PATTERN)) {
        MaskIpv4(maskedResult);
        return maskedResult;
    }
    // Mask ipv6 address.
    if (std::regex_match(maskedResult, IPV6_PATTERN) || std::regex_match(maskedResult, IPV6_MASK_PATTERN)) {
        MaskIpv6(maskedResult);
        return maskedResult;
    }
    return input;
}

std::string CombineStrings(const std::vector<std::string> &strs, const std::string &spliter)
{
    std::string res;
    for (size_t i = 0; i < strs.size(); ++i) {
        if (!strs[i].empty()) {
            res += strs[i];
            if (i < strs.size() - 1) {
                res += spliter;
            }
        }
    }
    return res;
}
std::string CombineStringsAnonymous(const std::vector<std::string> &strs, const std::string &spliter, bool plain)
{
    std::string res;
    for (size_t i = 0; i < strs.size(); ++i) {
        if (!strs[i].empty()) {
            res += ToAnonymousIp(strs[i], plain);
            if (i < strs.size() - 1) {
                res += spliter;
            }
        }
    }
    return res;
}

std::string ConvertSockType(int sockType)
{
    switch (static_cast<curlsocktype>(sockType)) {
        case CURLSOCKTYPE_IPCXN:
            return "IpConnection";
        case CURLSOCKTYPE_ACCEPT:
            return "Accept";
        case CURLSOCKTYPE_LAST:
            return "Invalid";
        default:
            break;
    }
    return "Invalid";
}

std::string DoubleToString(double num, int precision)
{
    std::string str = std::to_string(num);
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(precision) << num;
    return oss.str();
}

void FdsanSetOwnerTag(int fd)
{
#ifndef NODE_RCP
    fdsan_exchange_owner_tag(fd, 0, LOG_DOMAIN);
#else
    (void)fd;
#endif
}

int FdsanCloseWithTag(int fd)
{
#ifndef NODE_RCP
    return fdsan_close_with_tag(fd, LOG_DOMAIN);
#else
    return close(fd);
#endif
}

bool SetEqual(const std::set<std::string> &s1, const std::set<std::string> &s2)
{
    if (s1.size() != s2.size()) {
        return false;
    }
    for (auto it1 = s1.begin(), it2 = s2.begin(); it1 != s1.end() && it2 != s2.end(); ++it1, ++it2) {
        if (*it1 != *it2) {
            return false;
        }
        if (s1.empty() || s2.empty()) {
            RCP_LOGE("s1 or s2 is setted to empty.");
        }
    }
    return true;
}

uint64_t GetCurrentSteadyTimeS()
{
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

uint64_t GetCurrentSteadyTimeMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

uint64_t GetCurrentSystemTimeMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch())
        .count();
}

void RunInFfrtIfNotSdkOrRunSync(const std::function<void()> &func, const std::string &taskName)
{
    SafeAsyncTaskHolder::GetInstance().Submit2Ffrt(std::function(func), taskName);
}

void SafeAsyncTaskHolder::RunInNewThread(std::function<void()> &&func, std::string &&taskName)
{
    counter++;
    std::function temp = [myFunc = std::move(func), myName = std::move(taskName), &myCounter = counter]() {
        pthread_setname_np(pthread_self(), myName.c_str());
        myFunc();
        myCounter--;
        myCounter.notify_one();
    };
    std::thread(std::move(temp)).detach();
}

void SafeAsyncTaskHolder::Submit2Ffrt(std::function<void()> &&func, const std::string &taskName)
{
    counter++;
    std::function temp = [myFunc = std::move(func), &myCounter = counter]() {
        myFunc();
        myCounter--;
        myCounter.notify_one();
    };
    // For SDK, depending on ffrt would meet compile error.
#ifdef ENABLE_FFRT_IF_NOT_SDK
    ffrt::submit(std::move(temp), ffrt::task_attr{}.name(taskName.c_str()));
#else
    temp();
#endif
}

namespace AuthChallenge {
std::string TrimBlankAndTab(const std::string &str)
{
    auto s = Strip(str, ' ');
    s = Strip(s, '\t');
    s = Strip(str, ' ');
    s = Strip(s, '\t');
    return s;
}

bool ValidateSingleParameter(const std::string& rawValue, std::string& parsedValue)
{
    // Verify parameter name.
    if (rawValue.empty()) {
        return false;
    }
    if (rawValue.front() == QUOTES_CHAR && rawValue.back() == QUOTES_CHAR) {
        // Handle quotation string.
        if (rawValue.size() < QUOTES_LEN) {
            return false;
        }
        std::string innerValue = Strip(rawValue, QUOTES_CHAR);
        // Quoted strings must not contain unescaped quotation marks.
        if (innerValue.find(QUOTES_CHAR) != std::string::npos) {
            return false;
        }
        parsedValue = innerValue;
    } else {
        parsedValue = rawValue;
    }
    return true;
}

bool ProcessParameterPair(const std::string& paramPair, std::unordered_map<std::string, std::string>& challenge)
{
    if (paramPair.empty() || !regex_match(paramPair, SINGLE_PARAM_REGEX)) {
        RCP_LOGD("ProcessParameterPair paramPair is not match.");
        return false;
    }
    size_t equalPos = paramPair.find('=');
    if (equalPos == std::string::npos || equalPos == paramPair.size() - 1 || equalPos == 0) {
        return false;
    }
    std::string value;
    if (!ValidateSingleParameter(paramPair.substr(equalPos + 1), value)) {
        return false;
    }
    challenge[paramPair.substr(1, equalPos - 1)] = value;
    return true;
}

bool ParseParameters(const std::string& paramsStr, std::unordered_map<std::string, std::string>& challenge)
{
    RCP_LOGD("ParseParameters in.");
    size_t paramStart = 0;
    bool inQuotes = false;
    const size_t len = paramsStr.length();
    for (size_t i = 0; i <= len; ++i) {
        if (i < len && paramsStr[i] == QUOTES_CHAR) {
            inQuotes = !inQuotes;
            continue;
        }
        // Commas not within quotation marks, or at the end of a string.
        if (!inQuotes && (i == len || paramsStr[i] == ',')) {
            std::string paramPair;
            if (paramStart < paramsStr.size() && i <= paramsStr.size() + paramStart && i >= paramStart) {
                paramPair = paramsStr.substr(paramStart, i - paramStart);
            }
            if (!ProcessParameterPair(paramPair, challenge)) {
                return false;
            }
            paramStart = i + 1;
        }
    }
    return !inQuotes;
}

bool ParseChallenge(const std::string& challengeStr, std::unordered_map<std::string, std::string>& challenge)
{
    RCP_LOGD("ParseChallenge in.");
    challenge.clear();
    size_t firstSpace = challengeStr.find(' ');
    std::string scheme = firstSpace == std::string::npos ? challengeStr : challengeStr.substr(0, firstSpace);
    if (!std::regex_match(scheme, SCHEME_REGEX)) {
        return false;
    }
    challenge["type"] = scheme;
    return firstSpace == std::string::npos || ParseParameters(challengeStr.substr(firstSpace), challenge);
}

bool ProcessChallenge(const std::string& trimAuth, size_t challengeStart, size_t challengeEnd,
    std::vector<std::unordered_map<std::string, std::string>>& challenges)
{
    RCP_LOGD("ProcessChallenge in.");
    if (challengeStart >= challengeEnd || challengeEnd > trimAuth.length()) {
        return false;
    }
    std::string challengeStr = TrimBlankAndTab(trimAuth.substr(challengeStart, challengeEnd - challengeStart));
    std::unordered_map<std::string, std::string> challenge;
    if (challengeStr.empty() || !ParseChallenge(challengeStr, challenge)) {
        challenges.clear();
        return false;
    }
    challenges.emplace_back(challenge);
    return true;
}

bool IsNextSegmentAuthScheme(const std::string& str, size_t next)
{
    size_t nextNonSpace = str.find_first_not_of(' ', next + 1);
    if (nextNonSpace == std::string::npos) {
        return false;
    }
    size_t segmentEnd = std::min(str.find(' ', nextNonSpace), str.find(',', nextNonSpace));
    if (segmentEnd == std::string::npos) {
        segmentEnd = str.length();
    }
    std::string trimmed = TrimBlankAndTab(str.substr(nextNonSpace, segmentEnd - nextNonSpace));
    // There should be no equal sign after the authentication scheme (the equal sign is only used for parameter names).
    return !trimmed.empty() && trimmed.find('=') == std::string::npos;
}

size_t FindChallengeEnd(const std::string& str, size_t startPos)
{
    bool inQuotes = false;
    const size_t len = str.length();
    
    for (size_t i = startPos; i < len; ++i) {
        if (str[i] == QUOTES_CHAR) {
            inQuotes = !inQuotes;
            continue;
        }
        // Comma encountered outside of quotation marks, with a new authentication scheme following the comma.
        if (!inQuotes && str[i] == ',' && IsNextSegmentAuthScheme(str, i)) {
            RCP_LOGD("FindChallengeEnd end: %{public}d", static_cast<int>(i));
            return i;
        }
    }
    return len;
}

void ParseAuthHeader(const std::string& authHeader,
    std::vector<std::unordered_map<std::string, std::string>>& challenges)
{
    RCP_LOGD("ParseAuthHeader in.");
    challenges.clear();
    std::string trimAuth = TrimBlankAndTab(authHeader);
    if (trimAuth.empty() || !std::regex_match(trimAuth, AUTH_FORMAT)) {
        RCP_LOGD("ParseAuthHeader not match auth regex.");
        return;
    }
    size_t challengeStart = 0;
    const size_t len = trimAuth.length();
    while (challengeStart < len) {
        size_t challengeEnd = FindChallengeEnd(trimAuth, challengeStart);
        // Extract and address current challenges.
        if (!ProcessChallenge(trimAuth, challengeStart, challengeEnd, challenges)) {
            RCP_LOGD("ParseAuthHeader ProcessChallenge is fail.");
            return;
        }
        // Move to the start of the next challenge (skip the comma).
        challengeStart = (challengeEnd < len) ? challengeEnd + 1 : len;
    }
}
} // namespace OHOS::NetStackExt::CommonUtils::AuthChallenge
} // namespace OHOS::NetStackExt::CommonUtils
