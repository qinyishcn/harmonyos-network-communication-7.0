/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTECOMMUNICATIONKIT_DATA_RECORDER_H
#define REMOTECOMMUNICATIONKIT_DATA_RECORDER_H

#include <memory>
#include <string>
#include "rcp/configuration.h"

namespace OHOS::NetStackExt::Rcp {
class DataRecorder {
public:
    DataRecorder() = delete;
    explicit DataRecorder(OnDataReceiveCallback onDataReceive);
    void RecordData(const std::shared_ptr<std::string> &data,
                    const DeferredDataReceiveCallbackResultCallback &deferredResultCallback);

private:
    OnDataReceiveCallback onDataReceive_;
};
} // namespace OHOS::NetStackExt::Rcp
#endif // REMOTECOMMUNICATIONKIT_DATA_RECORDER_H
