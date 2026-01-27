/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_EXPIRATION_POLICY_H
#define REMOTE_COMMUNICATION_EXPIRATION_POLICY_H

#include <optional>
#include <chrono>
#include <string>

namespace OHOS::NetStackExt::Rcp::Cache {

struct ExpirationPolicy {
    using Time = std::chrono::time_point<std::chrono::system_clock>;
    enum class Kind { Never, Absolute, Relative, Sliding };

    Kind kind = Kind::Never;

    std::optional<Time> absolute = {};
    std::optional<std::chrono::milliseconds> relative = {};
    std::optional<std::chrono::milliseconds> sliding = {};

    std::optional<std::string> extra = {};

    static ExpirationPolicy Never()
    {
        return ExpirationPolicy{};
    }

    static ExpirationPolicy Absolute(const Time &time)
    {
        return ExpirationPolicy{Kind::Absolute, time};
    }

    static ExpirationPolicy Relative(const std::chrono::milliseconds interval)
    {
        return ExpirationPolicy{Kind::Relative, {}, interval};
    }

    static ExpirationPolicy Sliding(const std::chrono::milliseconds interval)
    {
        return ExpirationPolicy{Kind::Sliding, {}, {}, interval};
    }
};
} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_EXPIRATION_POLICY_H
