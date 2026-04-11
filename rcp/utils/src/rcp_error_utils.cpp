/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#include "rcp_error_utils.h"
#include <unordered_map>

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

} // namespace OHOS::NetStackExt::Rcp
