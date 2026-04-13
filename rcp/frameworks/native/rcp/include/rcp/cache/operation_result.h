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

#ifndef REMOTE_COMMUNICATION_OPERATION_RESULT_H
#define REMOTE_COMMUNICATION_OPERATION_RESULT_H

#include <functional>
#include <string>
#include <optional>
#include <utility>

#include "rcp/error.h"

namespace OHOS::NetStackExt::Rcp::Cache {

template <typename T> struct OperationResult {
    explicit OperationResult(T result) : value(std::move(result)), isOk(true) {}

    OperationResult() = delete;

    OperationResult(std::string errorMessage, Error errorCode)
        : errorMessage(std::move(errorMessage)), errorCode(errorCode)
    {
    }
    std::optional<T> value;
    bool isOk = false;
    std::string errorMessage;
    Error errorCode = Error::Internal;

    T &Value()
    {
        return value.value();
    }

    const T &Value() const
    {
        return value.value();
    }

    static OperationResult Success(T result)
    {
        return OperationResult(std::move(result));
    }

    static OperationResult Error(std::string errorMessage, Error errorCode)
    {
        return {std::move(errorMessage), errorCode};
    }

    template <typename V> static OperationResult Error(const OperationResult<V> src)
    {
        return {src.errorMessage, src.errorCode};
    }

    explicit operator bool() const
    {
        return isOk;
    }
};

template <> struct OperationResult<void> {
    bool isOk = false;
    std::string errorMessage;
    Error errorCode = Error::Internal;

    static OperationResult<void> Success()
    {
        return {true, "", Error::Internal};
    }

    template <typename T> static OperationResult<void> Error(const OperationResult<T> src)
    {
        return {false, src.errorMessage, src.errorCode};
    }

    static OperationResult<void> Error(std::string errorMessage, enum Error errorCode)
    {
        return {false, std::move(errorMessage), errorCode};
    }

    explicit operator bool() const
    {
        return isOk;
    }
};

using VoidResult = OperationResult<void>;
using StringResult = OperationResult<std::string>;
using BoolResult = OperationResult<bool>;

template <typename T> using OperationCompletedCallback = std::function<void(const OperationResult<T> &)>;

enum class Details { Suppress };

template <typename T> T ToSimple(const OperationResult<T> &fullResult)
{
    return fullResult ? fullResult.Value() : T();
}

} // namespace OHOS::NetStackExt::Rcp::Cache

#endif // REMOTE_COMMUNICATION_OPERATION_RESULT_H
