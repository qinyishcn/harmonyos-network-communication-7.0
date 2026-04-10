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

#include "request_tracer.h"

#include <atomic>

#include "hitrace_meter.h"

namespace OHOS::NetStackExt::RequestTracer {

Trace::~Trace() = default;

Trace::Trace(std::string className, int32_t idNum)
    : className_(std::move(className)), stageName_(std::nullopt), idNum_(idNum)
{
}

int32_t Trace::GenerateId()
{
    static std::atomic_int32_t idNum = 0;
    return ++idNum;
}

Trace::Trace(const std::string &className) : Trace(className, GenerateId()) {}

void Trace::Tracepoint(const std::string &stage)
{
    if (stage == stageName_) {
        return;
    }
    Finish();
    stageName_ = stage;
    StartAsyncTrace(HITRACE_TAG_NET, className_ + "$$" + *stageName_, idNum_);
}

void OHOS::NetStackExt::RequestTracer::Trace::Finish()
{
    if (stageName_) {
        FinishAsyncTrace(HITRACE_TAG_NET, className_ + "$$" + *stageName_, idNum_);
    }
}
} // namespace OHOS::NetStackExt::RequestTracer
