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

#ifndef REMOTE_COMMUNICATION_ERROR_UTILS_H
#define REMOTE_COMMUNICATION_ERROR_UTILS_H

#include <string>
#include "rcp/error.h"

namespace OHOS::NetStackExt::CommonUtils {
const char *GetStringifiedRcpError(Rcp::Error code);

bool IsRcpCode(uint32_t code);

std::string ConvertErrorSToString(uint32_t errCode);
} // namespace OHOS::NetStackExt::CommonUtils
#endif /* REMOTE_COMMUNICATION_ERROR_UTILS_H */