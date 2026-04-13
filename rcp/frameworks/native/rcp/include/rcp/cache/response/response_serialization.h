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

#ifndef REMOTE_COMMUNICATION_RESPONSE_SERIALIZATION_H
#define REMOTE_COMMUNICATION_RESPONSE_SERIALIZATION_H

#include "rcp/cache/operation_result.h"
#include "rcp/cache/persistent/value.h"
#include "rcp/cache/response/response_cache.h"

namespace OHOS::NetStackExt::Rcp::Cache::RSerialization {
using SerializeResult = OperationResult<std::shared_ptr<CacheValue>>;
using DeserializeResult = OperationResult<std::shared_ptr<CachedResponse>>;

SerializeResult Serialize(const CachedResponse &response);
DeserializeResult Deserialize(std::shared_ptr<CacheValue> &serializedResponse);
DeserializeResult ParseMetaData(const std::string &stringifiedMetaData);
} // namespace OHOS::NetStackExt::Rcp::Cache::RSerialization

#endif // REMOTE_COMMUNICATION_RESPONSE_SERIALIZATION_H
