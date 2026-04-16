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

#include <dlfcn.h>
#include <sstream>
#include <openssl/sha.h>

#include "rcp/curl/cookie_repo_map.h"
#include "rcp_native_log.h"
namespace OHOS::NetStackExt::Rcp {
CookieRepoMap::CurlCookiePair::CurlCookiePair(const std::string &identifier) {
    curl = curl_easy_init();
    share = curl_share_init();
    cookieFileName = SAND_BOX_PATH + identifier + FIX_FILE_TAIL;
    if (curl && share) {
        curl_easy_setopt(curl, CURLOPT_ENABLE_COOKIE_VALUE_CHANGE, 1L);
        curl_easy_setopt(curl, CURLOPT_COOKIES_LINE_MAX_SIZE_MULTIPLIER, 2L);
        curl_easy_setopt(curl, CURLOPT_COOKIES_ENCODER, EncryptData);
        curl_easy_setopt(curl, CURLOPT_COOKIES_ENCODER_DATA, nullptr);
        curl_easy_setopt(curl, CURLOPT_COOKIES_DECODER, DecryptData);
        curl_easy_setopt(curl, CURLOPT_COOKIES_DECODER_DATA, nullptr);
        curl_easy_setopt(curl, CURLOPT_COOKIES_ENCODER_FREE, EncryptDataFree);
        curl_easy_setopt(curl, CURLOPT_COOKIES_ENCODER_FREE_DATA, nullptr);
        curl_easy_setopt(curl, CURLOPT_COOKIES_DECODER_FREE, DecryptDataFree);
        curl_easy_setopt(curl, CURLOPT_COOKIES_DECODER_FREE_DATA, nullptr);
        curl_share_setopt(share, CURLSHOPT_SHARE, CURL_LOCK_DATA_COOKIE);
        curl_easy_setopt(curl, CURLOPT_COOKIEJAR, cookieFileName.c_str());
        curl_easy_setopt(curl, CURLOPT_COOKIEFILE, cookieFileName.c_str());
        curl_easy_setopt(curl, CURLOPT_SHARE, share);
        curl_easy_setopt(curl, CURLOPT_COOKIELIST, "RELOAD");
    }
    std::list<ResponseCookies> lastCookies;
    GetCookies(lastCookies);
    std::list<ResponseCookies> cookies;
    for (auto &cookie : lastCookies) {
        if (cookie.expires == "0") {
            cookie.expires = "1";
            cookies.push_back(std::move(cookie));
        }
    }
    SetCookies(cookies);
}

CookieRepoMap::CurlCookiePair::~CurlCookiePair() {
    if (curl) {
        curl_easy_cleanup(curl);
    }
    if (share) {
        curl_share_cleanup(share);
    }
}

bool CookieRepoMap::CurlCookiePair::SetCookies(const std::list<ResponseCookies> &responseCookies)
{
    if (curl == nullptr || share == nullptr) {
        return false;
    }
    for (const ResponseCookies& cookie : responseCookies) {
        std::string cookieStr = (cookie.httpOnly.value_or(false) ? std::string(HTTP_ONLY_PREFIX) : "") +
                                (cookie.domain) + '\t' +
                                (!cookie.domain.empty() && cookie.domain.front() == '.' ? "TRUE" : "FALSE") + '\t' +
                                (cookie.path.empty() ? "/" : cookie.path) + '\t' +
                                (cookie.secure.value_or(false) ? "TRUE" : "FALSE") + '\t' +
                                (cookie.expires.empty() ? "0" : cookie.expires) + '\t' +
                                (cookie.name) + "\t" +
                                (cookie.value);
        curl_easy_setopt(curl, CURLOPT_COOKIELIST, cookieStr.c_str());
    }
    curl_easy_setopt(curl, CURLOPT_COOKIELIST, "FLUSH");
    return true;
}

bool CookieRepoMap::CurlCookiePair::GetCookies(std::list<ResponseCookies> &cookies)
{
    if (curl == nullptr || share == nullptr) {
        return false;
    }
    cookies.clear();
    curl_slist *ptr = nullptr;
    curl_easy_getinfo(curl, CURLINFO_COOKIELIST, &ptr);
    auto originalPtr = ptr;
    while (ptr) {
        if (!ptr->data) {
            ptr = ptr->next;
            continue;
        }
        std::istringstream iss(ptr->data);
        std::string field;
        std::vector<std::string> fields;
        while (std::getline(iss, field, '\t')) {
            fields.emplace_back(std::move(field));
            field = "";
        }
        if (fields.size() < COOKIE_INDEX_COUNT - 1) {
            ptr = ptr->next;
            continue;
        }
        ResponseCookies responseCookies;
        responseCookies.domain = std::move(fields[INDEX_DOMAIN]);
        responseCookies.path = std::move(fields[INDEX_PATH]);
        responseCookies.secure = fields[INDEX_SECURE] == "TRUE";
        responseCookies.expires = std::move(fields[INDEX_EXPIRES]);
        responseCookies.name = std::move(fields[INDEX_NAME]);
        responseCookies.value = fields.size() >= COOKIE_INDEX_COUNT ? std::move(fields[INDEX_VALUE]) : "";
        if (responseCookies.domain.length() >= HTTP_ONLY_PREFIX.length() &&
            responseCookies.domain.substr(0, HTTP_ONLY_PREFIX.length()) == HTTP_ONLY_PREFIX) {
            responseCookies.domain = responseCookies.domain.substr(HTTP_ONLY_PREFIX.length());
            responseCookies.httpOnly = true;
        }
        cookies.push_back(std::move(responseCookies));
        ptr = ptr->next;
    }
    curl_slist_free_all(originalPtr);
    return true;
}

void CookieRepoMap::CurlCookiePair::Share(CURL *c)
{
    if (c == nullptr || share == nullptr) {
        return;
    }
    curl_easy_setopt(c, CURLOPT_COOKIEFILE, "");
    curl_easy_setopt(c, CURLOPT_SHARE, share);
}

void CookieRepoMap::CurlCookiePair::FlushCookies()
{
    if (curl) {
        curl_easy_setopt(curl, CURLOPT_COOKIELIST, "FLUSH");
    }
}

CookieRepoMap::Iter CookieRepoMap::GetRepoIter(const std::string &identifier)
{
    auto iter = map.find(identifier);
    if (iter == map.end()) {
        iter = map.emplace(std::piecewise_construct,
                           std::forward_as_tuple(identifier), std::forward_as_tuple(identifier)).first;
    }
    return iter;
}

bool CookieRepoMap::SetCookies(const std::string &identifier, const std::list<ResponseCookies> &responseCookies)
{
    return GetRepoIter(identifier)->second.SetCookies(responseCookies);
}

bool CookieRepoMap::GetCookies(const std::string &identifier, std::list<ResponseCookies> &cookies)
{
    return GetRepoIter(identifier)->second.GetCookies(cookies);
}

void CookieRepoMap::ShareWithCookieRepo(CURL *curl, const std::string &identifier)
{
    GetRepoIter(identifier)->second.Share(curl);
}

void CookieRepoMap::FlushRepo(const std::string &identifier)
{
    auto iter =  map.find(identifier);
    if (iter != map.end()) {
        iter->second.FlushCookies();
    }
}

void CookieRepoMap::FlushAll()
{
    std::for_each(map.begin(), map.end(), [](auto &pair) {
        pair.second.FlushCookies();
    });
}

char* CookieRepoMap::EncryptData(char *data, void *)
{
    return data;
}

char *CookieRepoMap::DecryptData(char *data, void *)
{
    return data;
}

void CookieRepoMap::EncryptDataFree(char *data, void *)
{
}

void CookieRepoMap::DecryptDataFree(char *data, void *)
{
}
} // namespace OHOS::NetStackExt::Rcp