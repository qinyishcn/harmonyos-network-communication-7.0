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
