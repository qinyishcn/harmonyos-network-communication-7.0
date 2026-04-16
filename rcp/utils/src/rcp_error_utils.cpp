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

#include "rcp_error_utils.h"
#include <unordered_map>
#include "rcp/curl/curl_error_convertor.h"

namespace OHOS::NetStackExt::CommonUtils {

using namespace Rcp;

static std::unordered_map<Error, const char *> errorMap = {
    {Error::PermissionDenied, "Permission Denied"},
    {Error::Parameter, "Parameter Error"},
    {Error::InvalidParameter, "Parameter Error"},
    {Error::NullPtr, "Internal Error"},
    {Error::Internal, "Internal Error"},
    {Error::MethodNotSupported, "Method not supported"},
    {Error::InvalidContentType, "Invalid content type"},
    {Error::ProxyTypeNotSupported, "Proxy type not supported"},
    {Error::GetSystemProxyFailed, "Get system proxy failed"},
    {Error::SessionComesMaxSize, "Sessions number reached limit"},
    {Error::SessionClosed, "Session is closed"},
    {Error::RequestIsCanceled, "Request is canceled"},
    {Error::InvalidResponse, "The response is invalid"},
    {Error::OutOfMemory, "Out of memory"},
    {Error::CannotConvertToUrl, "Cannot convert to URL"},
    {Error::CannotOpenFile, "Cannot open file"},
    {Error::CannotCreateDirectory, "Cannot create directory"},
    {Error::CellularCannotEstablishLink, "Cannot establish cellular link"},
    {Error::FileSystem, "File system IO error"},
    {Error::ForbiddenCleartext, "Plaintext transmission is forbidden"},
};

const char *GetStringifiedRcpError(Error code)
{
    auto find = errorMap.find(code);
    if (find == errorMap.end()) {
        return "Unknown Error";
    }
    return find->second;
}

bool IsRcpCode(uint32_t code)
{
    auto find = errorMap.find(static_cast<Error>(code));
    return find != errorMap.end();
}

std::string ConvertErrorSToString(uint32_t errCode)
{
    return CurlErrorConvertor::GetErrorString(errCode);
}
} // namespace OHOS::NetStackExt::CommonUtils