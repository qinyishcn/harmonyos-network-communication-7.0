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
#include <hks_type.h>
#include <hks_param.h>
#include <hks_api.h>
#include <random>
#include <vector>
#include <cstring>

#include "rcp/curl/cookie_repo_map.h"
#include "rcp_native_log.h"
namespace OHOS::NetStackExt::Rcp {

namespace {
    constexpr const char* HUKS_KEY_ALIAS = "rcp_gcm128_key_for_cookie";
}

struct HksParamSetWrapper {
    struct HksParamSet* paramSet = nullptr;
    
    ~HksParamSetWrapper() {
        if (paramSet) {
            (void)HksFreeParamSet(&paramSet);
        }
    }
    
    bool Init(const struct HksParam* params, uint32_t paramCount) {
        int32_t ret = HksInitParamSet(&paramSet);
        if (ret != 0) {
            return false;
        }
        ret = HksAddParams(paramSet, params, paramCount);
        if (ret != 0) {
            return false;
        }
        ret = HksBuildParamSet(&paramSet);
        return ret == 0;
    }
    
    operator struct HksParamSet*() const { return paramSet; }
};

static const char BASE64_ALPHABET[] = 
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static std::string Base64Encode(const uint8_t* data, size_t len) {
    std::string result;
    result.reserve(((len + 2) / 3) * 4);
    
    for (size_t i = 0; i < len; i += 3) {
        uint32_t block = 0;
        int block_size = 0;
        
        for (int j = 0; j < 3 && i + j < len; j++) {
            block = (block << 8) | data[i + j];
            block_size++;
        }
        
        block <<= (3 - block_size) * 8;
        
        for (int j = 0; j < 4; j++) {
            if (j < block_size + 1) {
                result.push_back(BASE64_ALPHABET[(block >> (18 - j * 6)) & 0x3F]);
            } else {
                result.push_back('=');
            }
        }
    }
    
    return result;
}

static std::vector<uint8_t> Base64Decode(const std::string& base64_str) {
    std::vector<uint8_t> result;
    uint32_t buffer = 0;
    int bits_collected = 0;
    
    for (char c : base64_str) {
        if (c == '=') {
            break;
        }
        
        const char* pos = strchr(BASE64_ALPHABET, c);
        if (!pos) {
            continue;
        }
        
        uint8_t value = static_cast<uint8_t>(pos - BASE64_ALPHABET);
        buffer = (buffer << 6) | value;
        bits_collected += 6;
        
        if (bits_collected >= 8) {
            bits_collected -= 8;
            result.push_back(static_cast<uint8_t>((buffer >> bits_collected) & 0xFF));
        }
    }
    
    return result;
}

static bool IsKeyExist() {
    struct HksBlob alias = {
        .size = static_cast<uint32_t>(strlen(HUKS_KEY_ALIAS)),
        .data = const_cast<uint8_t*>(reinterpret_cast<const uint8_t*>(HUKS_KEY_ALIAS))
    };
    
    int32_t ret = HksKeyExist(&alias, nullptr);
    return ret == 0;
}

static bool GenerateKey() {
    struct HksBlob alias = {
        .size = static_cast<uint32_t>(strlen(HUKS_KEY_ALIAS)),
        .data = const_cast<uint8_t*>(reinterpret_cast<const uint8_t*>(HUKS_KEY_ALIAS))
    };
    
    struct HksParam params[] = {
        { .tag = HKS_TAG_ALGORITHM, .uint32Param = HKS_ALG_AES },
        { .tag = HKS_TAG_KEY_SIZE, .uint32Param = HKS_AES_KEY_SIZE_128 },
        { .tag = HKS_TAG_PURPOSE, .uint32Param = HKS_KEY_PURPOSE_ENCRYPT | HKS_KEY_PURPOSE_DECRYPT },
        { .tag = HKS_TAG_PADDING, .uint32Param = HKS_PADDING_NONE },
        { .tag = HKS_TAG_BLOCK_MODE, .uint32Param = HKS_MODE_GCM }
    };
    
    HksParamSetWrapper paramSetWrapper;
    if (!paramSetWrapper.Init(params, sizeof(params) / sizeof(params[0]))) {
        return false;
    }
    
    int32_t ret = HksGenerateKey(&alias, paramSetWrapper, nullptr);
    if (ret == 0) {
        RCP_LOGI("Generated new AES-128-GCM key with alias: %s", HUKS_KEY_ALIAS);
        return true;
    }
    
    RCP_LOGE("Failed to generate key, error: %d", ret);
    return false;
}

static bool EnsureHuksInitialized() {
    static std::once_flag initFlag;
    static bool initialized = false;
    
    std::call_once(initFlag, []() {
        if (IsKeyExist()) {
            RCP_LOGI("Key already exists with alias: %s", HUKS_KEY_ALIAS);
            initialized = true;
            return;
        }
        
        RCP_LOGI("Key not found, generating new key...");
        initialized = GenerateKey();
        if (initialized) {
            RCP_LOGI("Key generated successfully");
        } else {
            RCP_LOGE("Failed to generate key");
        }
    });
    
    return initialized;
}

static bool EncryptWithHuks(const uint8_t* plaintext, size_t plaintext_len,
                            std::vector<uint8_t>& ciphertext,
                            std::vector<uint8_t>& nonce,
                            std::vector<uint8_t>& tag) {
    if (!EnsureHuksInitialized()) {
        return false;
    }
    
    nonce.resize(12);
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, 255);
    for (size_t i = 0; i < nonce.size(); i++) {
        nonce[i] = static_cast<uint8_t>(dis(gen));
    }
    
    struct HksBlob alias = {
        .size = static_cast<uint32_t>(strlen(HUKS_KEY_ALIAS)),
        .data = const_cast<uint8_t*>(reinterpret_cast<const uint8_t*>(HUKS_KEY_ALIAS))
    };
    
    struct HksParam params[] = {
        { .tag = HKS_TAG_ALGORITHM, .uint32Param = HKS_ALG_AES },
        { .tag = HKS_TAG_PURPOSE, .uint32Param = HKS_KEY_PURPOSE_ENCRYPT },
        { .tag = HKS_TAG_KEY_SIZE, .uint32Param = HKS_AES_KEY_SIZE_128 },
        { .tag = HKS_TAG_PADDING, .uint32Param = HKS_PADDING_NONE },
        { .tag = HKS_TAG_BLOCK_MODE, .uint32Param = HKS_MODE_GCM },
        { .tag = HKS_TAG_NONCE, .blob = { .size = static_cast<uint32_t>(nonce.size()), .data = nonce.data() } }
    };
    
    HksParamSetWrapper paramSetWrapper;
    if (!paramSetWrapper.Init(params, sizeof(params) / sizeof(params[0]))) {
        return false;
    }
    
    struct HksBlob inData = { static_cast<uint32_t>(plaintext_len), const_cast<uint8_t*>(plaintext) };
    struct HksBlob outData = { 0, nullptr };
    
    int32_t ret = HksEncrypt(&alias, paramSetWrapper, &inData, &outData);
    if (ret == 0 && outData.data != nullptr) {
        if (outData.size > 16) {
            ciphertext.assign(outData.data, outData.data + outData.size - 16);
            tag.assign(outData.data + outData.size - 16, outData.data + outData.size);
        } else {
            tag.assign(outData.data, outData.data + outData.size);
        }
        
        if (outData.data) {
            free(outData.data);
        }
        return true;
    }
    
    RCP_LOGE("HksEncrypt failed, error: %d", ret);
    return false;
}

static bool DecryptWithHuks(const uint8_t* ciphertext, size_t ciphertext_len,
                            const std::vector<uint8_t>& nonce,
                            const std::vector<uint8_t>& tag,
                            std::vector<uint8_t>& plaintext) {
    if (!EnsureHuksInitialized()) {
        return false;
    }
    
    struct HksBlob alias = {
        .size = static_cast<uint32_t>(strlen(HUKS_KEY_ALIAS)),
        .data = const_cast<uint8_t*>(reinterpret_cast<const uint8_t*>(HUKS_KEY_ALIAS))
    };
    
    struct HksParam params[] = {
        { .tag = HKS_TAG_ALGORITHM, .uint32Param = HKS_ALG_AES },
        { .tag = HKS_TAG_PURPOSE, .uint32Param = HKS_KEY_PURPOSE_DECRYPT },
        { .tag = HKS_TAG_KEY_SIZE, .uint32Param = HKS_AES_KEY_SIZE_128 },
        { .tag = HKS_TAG_PADDING, .uint32Param = HKS_PADDING_NONE },
        { .tag = HKS_TAG_BLOCK_MODE, .uint32Param = HKS_MODE_GCM },
        { .tag = HKS_TAG_NONCE, .blob = { .size = static_cast<uint32_t>(nonce.size()), .data = const_cast<uint8_t*>(nonce.data()) } },
        { .tag = HKS_TAG_AE_TAG, .blob = { .size = static_cast<uint32_t>(tag.size()), .data = const_cast<uint8_t*>(tag.data()) } }
    };
    
    HksParamSetWrapper paramSetWrapper;
    if (!paramSetWrapper.Init(params, sizeof(params) / sizeof(params[0]))) {
        return false;
    }
    
    std::vector<uint8_t> inputData;
    inputData.reserve(ciphertext_len + tag.size());
    inputData.insert(inputData.end(), ciphertext, ciphertext + ciphertext_len);
    inputData.insert(inputData.end(), tag.begin(), tag.end());
    
    struct HksBlob inData = { static_cast<uint32_t>(inputData.size()), inputData.data() };
    struct HksBlob outData = { 0, nullptr };
    
    int32_t ret = HksDecrypt(&alias, paramSetWrapper, &inData, &outData);
    if (ret == 0 && outData.data != nullptr) {
        plaintext.assign(outData.data, outData.data + outData.size);
        if (outData.data) {
            free(outData.data);
        }
        return true;
    }
    
    RCP_LOGE("HksDecrypt failed, error: %d", ret);
    return false;
}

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
    if (data == nullptr || strlen(data) == 0) {
        return strdup("");
    }
    
    std::vector<uint8_t> ciphertext;
    std::vector<uint8_t> nonce;
    std::vector<uint8_t> tag;
    
    if (!EncryptWithHuks(reinterpret_cast<const uint8_t*>(data), strlen(data), ciphertext, nonce, tag)) {
        return strdup(data);
    }
    
    std::vector<uint8_t> combined;
    combined.reserve(nonce.size() + ciphertext.size() + tag.size());
    combined.insert(combined.end(), nonce.begin(), nonce.end());
    combined.insert(combined.end(), ciphertext.begin(), ciphertext.end());
    combined.insert(combined.end(), tag.begin(), tag.end());
    
    std::string base64_str = Base64Encode(combined.data(), combined.size());
    return strdup(base64_str.c_str());
}

char *CookieRepoMap::DecryptData(char *data, void *)
{
    if (data == nullptr || strlen(data) == 0) {
        return strdup("");
    }

    size_t len = strlen(data);
    while (len > 0 && (data[len-1] == '\n' || data[len-1] == '\r' || data[len-1] == ' ')) {
        len--;
    }
    
    if (len == 0) {
        return strdup("");
    }
    
    std::string cleanData(data, len);
    std::vector<uint8_t> combined = Base64Decode(cleanData);
    
    if (combined.size() < 28) {
        std::string result(cleanData);
        result += '\n';
        return strdup(result.c_str());
    }
    
    std::vector<uint8_t> nonce(combined.begin(), combined.begin() + 12);
    std::vector<uint8_t> tag(combined.end() - 16, combined.end());
    std::vector<uint8_t> ciphertext(combined.begin() + 12, combined.end() - 16);
    
    std::vector<uint8_t> plaintext;
    if (!DecryptWithHuks(ciphertext.data(), ciphertext.size(), nonce, tag, plaintext)) {
        std::string result(cleanData);
        result += '\n';
        return strdup(result.c_str());
    }
    
    std::string result(reinterpret_cast<char*>(plaintext.data()), plaintext.size());
    result += '\n';
    return strdup(result.c_str());
}

void CookieRepoMap::EncryptDataFree(char *data, void *)
{
    if (data) {
        free(data);
    }
}

void CookieRepoMap::DecryptDataFree(char *data, void *)
{
    if (data) {
        free(data);
    }
}
} // namespace OHOS::NetStackExt::Rcp
