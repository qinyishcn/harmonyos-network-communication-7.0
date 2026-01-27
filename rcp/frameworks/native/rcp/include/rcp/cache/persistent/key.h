/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_CACHE_KEY_H
#define REMOTE_COMMUNICATION_CACHE_KEY_H

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace OHOS::NetStackExt::Rcp::Cache {

class Key {
public:
    explicit Key(std::string value)
        : value_(std::make_shared<std::string>(std::move(value))), hash_(std::hash<std::string>{}(*value_))
    {
    }
    Key(const uint8_t *start, const uint8_t *end)
        : value_(std::make_shared<std::string>(start, end)), hash_(std::hash<std::string>{}(*value_))
    {
    }

    Key() : Key(""){};

    bool operator==(const Key &other) const
    {
        return *value_ == *other.value_;
    }

    [[nodiscard]] const std::string &ToString() const
    {
        return *value_;
    }

    [[nodiscard]] size_t Hash() const
    {
        return hash_;
    }

private:
    std::shared_ptr<std::string> value_;
    size_t hash_ = 0;
};

struct KeyHash {
    size_t operator()(const Key &key) const noexcept
    {
        return key.Hash();
    }
};

} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_CACHE_KEY_H
