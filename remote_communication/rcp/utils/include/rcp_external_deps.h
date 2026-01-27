/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_RCP_EXTERNAL_DEPS_H
#define REMOTE_COMMUNICATION_RCP_EXTERNAL_DEPS_H

namespace OHOS::NetStackExt::ExtDeps {
class RcpExternalDeps {
public:
    static bool IsDebugModeForSelf();
};

extern "C" __attribute__((visibility("default"))) bool IsDebugModeForSelf();

} // namespace OHOS::NetStackExt::ExtDeps
#endif // REMOTE_COMMUNICATION_RCP_EXTERNAL_DEPS_H
