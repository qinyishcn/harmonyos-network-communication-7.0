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

#ifndef REMOTE_COMMUNICATION_COMMON_UTILS_H
#define REMOTE_COMMUNICATION_COMMON_UTILS_H

#include <atomic>
#include <cstdint>
#include <string>
#include <iosfwd>
#include <list>
#include <set>
#include <utility>
#include <vector>
#include <filesystem>
#include <functional>
#include <memory>
#include <sys/types.h>

namespace OHOS::NetStackExt::Rcp {
class CurlRequestParser;
} // namespace OHOS::NetStackExt::Rcp

namespace OHOS::NetStackExt::NapiUtils {
struct SecureDataWrapper;
} // namespace OHOS::NetStackExt::NapiUtils

namespace OHOS::NetStackExt::CommonUtils {
enum SdkVersion {
    EIGHTEEN = 18
};

static constexpr const char *const HTTP_RESPONSE_HEADER_SEPARATOR = "\r\n\r\n";

struct SecureData {
    friend class Rcp::CurlRequestParser;
    friend struct NapiUtils::SecureDataWrapper;

    SecureData() = default;
    SecureData(const char *secureData, size_t length);
    explicit SecureData(const char *secureData);
    ~SecureData();

    SecureData(SecureData &&secureData) noexcept = delete;
    SecureData &operator=(SecureData &&secureData) noexcept = delete;

    SecureData(const SecureData &secureData);
    SecureData &operator=(const SecureData &secureData);
    void Swap(SecureData &secureData) noexcept;

    [[nodiscard]] bool Empty() const;

private:
    std::string data;
    SecureData(size_t length, char c);
};

class FrameExitTask {
    std::function<void()> func_;

public:
    explicit FrameExitTask(std::function<void()> func) : func_(std::move(func)) {}
    ~FrameExitTask()
    {
        func_();
    }
    FrameExitTask &operator=(const FrameExitTask &) = delete;
    FrameExitTask(const FrameExitTask &) = delete;
};

std::vector<std::string> Split(const std::string &str, const std::string &sep);

std::string Strip(const std::string &str, char ch = ' ');

std::string ToLower(const std::string &s);

bool HasInternetPermission();

bool IsCleartextCfgByNetComponent(const std::string &kitName);

bool IsCleartextCfgByRcpComponent();

bool IsCleartextPermittedByUrl(const std::string &url);

bool StartWith(const std::string &str, const std::string &prefix);

bool EndsWith(const std::string &str, const std::string &suffix);

bool IsHostNameExcluded(const std::string &url, const std::list<std::string> &exclusions);

void ParseUrlStr(const std::string &urlStr, std::string &host, uint16_t &port);

bool IsUnReserved(uint8_t in);

std::string EncodeUrlParam(const std::string &str);

bool PathExists(const std::string &path);

bool CreateParentDirectory(const std::filesystem::path &filepath);

std::string PathResolve(const std::string &path);

bool IsRegexValid(const std::string &regex);

std::string ReplaceCharacters(const std::string &input);

bool IsMatch(const std::string &str, const std::string &patternStr);

uint16_t GetPortFromUrl(std::string url);

std::string GetHostnameFromURL(std::string url);

std::string SimplifyPath(const std::string &path);

bool CreateParentDirectoryInternal(const std::filesystem::path &path);

uint64_t GetCurrentThreadId();

int DetectIPType(const std::string &ip);

bool IsValidIPV4(const std::string &ip);

bool IsValidIPV6(const std::string &ip);

bool IsValidIP(const std::string &ip, int af);

std::string ToAnonymousIp(const std::string &input, bool plain = true);

std::string CombineStrings(const std::vector<std::string> &strs, const std::string &spliter);
std::string CombineStringsAnonymous(const std::vector<std::string> &strs, const std::string &spliter, bool plain);

std::string ConvertSockType(int sockType);

std::string DoubleToString(double num, int precision);

void FdsanSetOwnerTag(int fd);

int FdsanCloseWithTag(int fd);

template <typename T> inline std::shared_ptr<T> AtomicLoadShared(const std::shared_ptr<T> &ptr)
{
    return std::atomic_load_explicit(&ptr, std::memory_order_acquire);
}

// here we use copy and std::move because atomic_store_explicit use like this.
template <typename T> inline void AtomicStoreShare(std::shared_ptr<T> &temp, std::shared_ptr<T> desired)
{
    std::atomic_store_explicit(&temp, std::move(desired), std::memory_order_release);
}

bool SetEqual(const std::set<std::string> &s1, const std::set<std::string> &s2);

uint64_t GetCurrentSteadyTimeS();

uint64_t GetCurrentSteadyTimeMs();

uint64_t GetCurrentSystemTimeMs();

void RunInFfrtIfNotSdkOrRunSync(const std::function<void()> &func, const std::string &taskName);

/*
 * This singleton is used for tasks that are difficult to manage when they are handed over to asynchronous threads,
 * waiting for the tasks to complete before the so is unloaded.
 * In fact, it is not recommended to use this singleton: you should always consider actively managing
 * the lifecycle of asynchronous tasks to avoid detached threads from not being reclaimed.
 * Use this singleton only when there are no better alternatives available.
 */
class SafeAsyncTaskHolder final {
public:
    void RunInNewThread(std::function<void()> &&func, std::string &&taskName);
    void Submit2Ffrt(std::function<void()> &&func, const std::string &taskName);
    static SafeAsyncTaskHolder &GetInstance()
    {
        static SafeAsyncTaskHolder instance;
        return instance;
    }
    SafeAsyncTaskHolder(const SafeAsyncTaskHolder &) = delete;
    SafeAsyncTaskHolder &operator=(const SafeAsyncTaskHolder &) = delete;
    SafeAsyncTaskHolder(SafeAsyncTaskHolder &&) = delete;
    SafeAsyncTaskHolder &operator=(SafeAsyncTaskHolder &&) = delete;

private:
    SafeAsyncTaskHolder() = default;
    ~SafeAsyncTaskHolder()
    {
        while (counter != 0) {
            counter.wait(std::max(counter.load(), uint64_t{1}));
        }
    }
    std::atomic_uint64_t counter = 0;
};

class DebugConfig {
public:
    static std::string MakeDebugEvent(std::string event, const std::string &url);
    static bool IsDebugMode();
private:
    static bool FetchDebugMode();
    DebugConfig() = default;
    ~DebugConfig() = default;
};

namespace AuthChallenge {
std::string TrimBlankAndTab(const std::string &str);

bool ValidateSingleParameter(const std::string& rawValue, std::string& parsedValue);

bool ProcessParameterPair(const std::string& paramPair, std::unordered_map<std::string, std::string>& challenge);

bool ParseParameters(const std::string& paramsStr, std::unordered_map<std::string, std::string>& challenge);

bool ParseChallenge(const std::string& challengeStr, std::unordered_map<std::string, std::string>& challenge);

bool ProcessChallenge(const std::string& trimAuth, size_t challengeStart, size_t challengeEnd,
    std::vector<std::unordered_map<std::string, std::string>>& challenges);

bool ProcessChallenge(const std::string& trimAuth, size_t challengeStart, size_t challengeEnd,
    std::vector<std::unordered_map<std::string, std::string>>& challenges);

bool IsNextSegmentAuthScheme(const std::string& str, size_t next);

size_t FindChallengeEnd(const std::string& str, size_t startPos);

void ParseAuthHeader(const std::string& authHeader,
    std::vector<std::unordered_map<std::string, std::string>>& challenges);
} // namespace OHOS::NetStackExt::CommonUtils::AuthChallenge
} // namespace OHOS::NetStackExt::CommonUtils
#endif /* REMOTE_COMMUNICATION_COMMON_UTILS_H */
