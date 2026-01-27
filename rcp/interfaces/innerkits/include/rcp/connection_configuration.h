/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_CONNECTION_CONFIGURATION_H
#define REMOTE_COMMUNICATION_CONNECTION_CONFIGURATION_H

#include <optional>

namespace OHOS::NetStackExt::Rcp {

struct ConnectionConfiguration {
    long maxConnectionsPerHost = 6;
    long maxTotalConnections = 64;
    long maxConnects = 64;
};

} // namespace OHOS::NetStackExt::Rcp

#endif // REMOTE_COMMUNICATION_CONNECTION_CONFIGURATION_H
