/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
