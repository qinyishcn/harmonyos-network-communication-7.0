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

#ifndef REMOTE_COMMUNICATION_ERROR_H
#define REMOTE_COMMUNICATION_ERROR_H

#include <cstdint>

namespace OHOS::NetStackExt::Rcp {
static constexpr const uint32_t ERROR_CODE_BASE = 1007900000;

enum Error : uint32_t {
    NoErr = 0,
    PermissionDenied = 201,
    Parameter = 401,
    DeviceNotSupport = 801,
    EmulatorNotSupport = 804,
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
    ForbiddenCleartext = ERROR_CODE_BASE + 201,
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
