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

#ifndef REMOTE_COMMUNICATION_COOKIE_REPO_MAP_H
#define REMOTE_COMMUNICATION_COOKIE_REPO_MAP_H

#include <string>
#include "curl/curl.h"
#include "rcp/http_options.h"
#include "rcp_native_common_utils.h"

namespace OHOS::NetStackExt::Rcp {
class CookieRepoMap {
    using RcpEncryptDataFunction = char *(*)(char *, uint8_t *, size_t);
    using RcpDecryptDataFunction = char *(*)(char *, uint8_t *, size_t);
    class CurlCookiePair {
        friend class CookieRepoMap;
    public:
        CurlCookiePair(const CurlCookiePair &) = delete;
        CurlCookiePair &operator=(const CurlCookiePair &) = delete;
        CurlCookiePair(CurlCookiePair &&) = delete;
        CurlCookiePair &operator=(CurlCookiePair &&) = delete;

        explicit CurlCookiePair(const std::string &identifier);
        ~CurlCookiePair();
        bool SetCookies(const std::list<ResponseCookies> &responseCookies);
        bool GetCookies(std::list<ResponseCookies> &cookies);
        void FlushCookies();
        void Share(CURL *c);
    private:
        CURL *curl = nullptr;
        CURLSH *share = nullptr;
        std::string cookieFileName;
        static const unsigned int INDEX_DOMAIN = 0;
        static const unsigned int INDEX_PATH = 2;
        static const unsigned int INDEX_SECURE = 3;
        static const unsigned int INDEX_EXPIRES = 4;
        static const unsigned int INDEX_NAME = 5;
        static const unsigned int INDEX_VALUE = 6;
        static const unsigned int COOKIE_INDEX_COUNT = 7;
        static constexpr std::string_view HTTP_ONLY_PREFIX = "#HttpOnly_";
    };
private:
    using Iter = std::unordered_map<std::string, CurlCookiePair>::iterator;
    std::unordered_map<std::string, CurlCookiePair> map;
    Iter GetRepoIter(const std::string &identifier);
    static char* EncryptData(char *data, void *userPtr);
    static char* DecryptData(char *data, void *userPtr);
    static void EncryptDataFree(char *data, void *);
    static void DecryptDataFree(char *data, void *);
    static inline const char* SAND_BOX_PATH = "/data/storage/el2/base/files/";
    static inline const char* FIX_FILE_TAIL = ".rcp_cookie";
public:
    bool SetCookies(const std::string &identifier, const std::list<ResponseCookies> &responseCookies);
    bool GetCookies(const std::string &identifier, std::list<ResponseCookies> &cookies);
    void ShareWithCookieRepo(CURL *curl, const std::string &identifier);
    void FlushRepo(const std::string &identifier);
    void FlushAll();
    CookieRepoMap() = default;
    CookieRepoMap(const CookieRepoMap &) = delete;
    CookieRepoMap &operator=(const CookieRepoMap &) = delete;
    CookieRepoMap(CookieRepoMap &&) = delete;
    CookieRepoMap &operator=(CookieRepoMap &&) = delete;
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_COOKIE_REPO_MAP_H
