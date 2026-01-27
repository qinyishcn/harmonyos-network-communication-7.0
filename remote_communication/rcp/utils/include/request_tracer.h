/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_REQUEST_TRACER_H
#define REMOTE_COMMUNICATION_REQUEST_TRACER_H

#include <optional>
#include <string>

namespace OHOS::NetStackExt::RequestTracer {
class Trace final {
public:
    Trace(std::string className, int32_t idNum);
    explicit Trace(const std::string &className);
    Trace() = delete;
    ~Trace();
    void Tracepoint(const std::string &stage);
    void Finish();

    static int32_t GenerateId();

private:
    std::string className_;
    std::optional<std::string> stageName_;
    int32_t idNum_;
};
} // namespace OHOS::NetStackExt::RequestTracer
#endif // REMOTE_COMMUNICATION_REQUEST_TRACER_H
