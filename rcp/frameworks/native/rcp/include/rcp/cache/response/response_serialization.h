/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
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
