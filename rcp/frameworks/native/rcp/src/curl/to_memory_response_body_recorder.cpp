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