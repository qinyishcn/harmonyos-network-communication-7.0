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