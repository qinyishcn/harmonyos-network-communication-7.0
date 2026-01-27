/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#include <utility>

#include "rcp/curl/response_body_recorder.h"

#include "rcp/response.h"

namespace OHOS::NetStackExt::Rcp {
static constexpr const size_t MAX_LIMIT = 50 * 1024 * 1024;

ToMemoryResponseBodyRecorder::ToMemoryResponseBodyRecorder(std::shared_ptr<Response> response)
    : response_(std::move(response))
{
}

size_t ToMemoryResponseBodyRecorder::RecordIncomingData(const void *buffer, size_t bufferSize)
{
    response_->AppendBody(buffer, bufferSize);
    if (response_->body_.data.size() >= MAX_LIMIT) {
        return CURL_WRITEFUNC_ERROR;
    }
    return bufferSize;
}

void ToMemoryResponseBodyRecorder::OnCancel()
{
    response_->body_.data.resize(0);
}

size_t ToMemoryResponseBodyRecorder::GetRecordedBytesCount()
{
    return response_->body_.data.size();
}

} // namespace OHOS::NetStackExt::Rcp