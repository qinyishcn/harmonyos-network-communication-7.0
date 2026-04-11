/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_CACHE_SERIALIZED_METADATA_H
#define REMOTE_COMMUNICATION_CACHE_SERIALIZED_METADATA_H

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace OHOS::NetStackExt::Rcp::Cache {

struct SerializedMetaData {
    explicit SerializedMetaData(std::vector<uint8_t> value)
        : value_(std::make_shared<std::vector<uint8_t>>(std::move(value)))
    {
    }

    SerializedMetaData(const uint8_t *start, const uint8_t *end)
        : value_(std::make_shared<std::vector<uint8_t>>(start, end))
    {
    }

    explicit SerializedMetaData(const std::string &value)
        : value_(std::make_shared<std::vector<uint8_t>>(value.begin(), value.end()))
    {
    }

    SerializedMetaData() = default;

    bool operator==(const SerializedMetaData &other) const
    {
        if (!value_ && !other.value_) {
            return true;
        }
        if (!value_ || !other.value_) {
            return false;
        }
        return *value_ == *other.value_;
    }

    [[nodiscard]] size_t Size() const
    {
        return !value_ ? 0 : value_->size();
    }

    [[nodiscard]] uint8_t *Data() const
    {
        return value_ ? value_->data() : nullptr;
    }

    [[nodiscard]] std::string ToString() const
    {
        return value_ == nullptr ? std::string() : std::string(value_->data(), value_->data() + value_->size());
    }

private:
    std::shared_ptr<std::vector<uint8_t>> value_;
};
} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_CACHE_SERIALIZED_METADATA_H
