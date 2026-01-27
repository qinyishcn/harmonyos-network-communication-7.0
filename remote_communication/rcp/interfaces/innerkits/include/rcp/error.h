/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_ERROR_H
#define REMOTE_COMMUNICATION_ERROR_H

#include <cstdint>

namespace OHOS::NetStackExt::Rcp {
static constexpr const uint32_t ERROR_CODE_BASE = 1007900000;

enum Error : uint32_t {
    PermissionDenied = 201,
    Parameter = 401,
    InvalidParameter = ERROR_CODE_BASE + 401,
    Internal = ERROR_CODE_BASE + 999,
    NullPtr = Internal,
    MethodNotSupported = ERROR_CODE_BASE + 998,
    InvalidContentType = ERROR_CODE_BASE + 997,
    ProxyTypeNotSupported = ERROR_CODE_BASE + 996,
    GetSystemProxyFailed = ERROR_CODE_BASE + 995,
    SessionComesMaxSize = ERROR_CODE_BASE + 994,
    SessionClosed = ERROR_CODE_BASE + 993,
    RequestIsCanceled = ERROR_CODE_BASE + 992,
    InvalidResponse = ERROR_CODE_BASE + 991,
    OutOfMemory = ERROR_CODE_BASE + 990,
    CannotConvertToUrl = ERROR_CODE_BASE + 989,
    CannotOpenFile = ERROR_CODE_BASE + 988,
    CannotCreateDirectory = ERROR_CODE_BASE + 987,
    CellularCannotEstablishLink = ERROR_CODE_BASE + 986,
    FileSystem = ERROR_CODE_BASE + 985,
};

static constexpr const uint32_t PERMISSION_DENIED = Error::PermissionDenied;
static constexpr const uint32_t PARAMETER_ERROR = Error::Parameter;
static constexpr const uint32_t ERROR_CODE_INTERNAL = Error::Internal;
static constexpr const uint32_t ERROR_CODE_NULLPTR = Error::NullPtr;
static constexpr const uint32_t ERROR_CODE_METHOD_NOT_SUPPORTED = Error::MethodNotSupported;
static constexpr const uint32_t ERROR_CODE_INVALID_CONTENT_TYPE = Error::InvalidContentType;
static constexpr const uint32_t ERROR_CODE_PROXY_TYPE_NOT_SUPPORTED = Error::ProxyTypeNotSupported;
static constexpr const uint32_t ERROR_CODE_GET_SYSTEM_PROXY_FAILED = Error::GetSystemProxyFailed;
static constexpr const uint32_t ERROR_CODE_SESSION_COMES_MAX_SIZE = Error::SessionComesMaxSize;
static constexpr const uint32_t ERROR_CODE_SESSION_CLOSED = Error::SessionClosed;
static constexpr const uint32_t ERROR_REQUEST_IS_CANCELED = Error::RequestIsCanceled;
static constexpr const uint32_t ERROR_CODE_CELLULAR_NOT_ESTABLISH_LINK = Error::CellularCannotEstablishLink;
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTE_COMMUNICATION_ERROR_H
