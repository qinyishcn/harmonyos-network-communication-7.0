/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_ERROR_UTILS_H
#define REMOTE_COMMUNICATION_ERROR_UTILS_H

#include "rcp/error.h"

namespace OHOS::NetStackExt::CommonUtils {
const char *GetStringifiedRcpError(Rcp::Error code);

bool IsRcpCode(uint32_t code);
} // namespace OHOS::NetStackExt::CommonUtils
#endif /* REMOTE_COMMUNICATION_ERROR_UTILS_H */