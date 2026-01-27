/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#include "rcp/response.h"
#include "rcp/curl/response_body_recorder.h"

namespace OHOS::NetStackExt::Rcp {
ToSimpleCallbackResponseBodyRecorder::ToSimpleCallbackResponseBodyRecorder(std::shared_ptr<Response> response)
{
    if (response && response->request_) {
        simpleCallback_ = response->request_->configuration_.tracingConfiguration.httpEventsHandler.simpleOnDataReceive;
    }
}

size_t ToSimpleCallbackResponseBodyRecorder::RecordIncomingData(const void *buffer, size_t bufferSize)
{
    if (!simpleCallback_ || !buffer || bufferSize == 0) {
        return 0;
    }
    auto data = std::make_shared<std::string>();
    data->append(reinterpret_cast<const char *>(buffer), bufferSize);
    auto size = simpleCallback_(data);
    recordedSize_ += size;
    return size;
}

void ToSimpleCallbackResponseBodyRecorder::OnCancel()
{
    recordedSize_ = 0;
    simpleCallback_ = nullptr;
}

size_t ToSimpleCallbackResponseBodyRecorder::GetRecordedBytesCount()
{
    return recordedSize_;
}
} // namespace OHOS::NetStackExt::Rcp