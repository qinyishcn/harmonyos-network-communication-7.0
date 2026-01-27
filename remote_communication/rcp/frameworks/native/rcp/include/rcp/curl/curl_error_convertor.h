/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef REMOTE_COMMUNICATION_CURL_ERROR_CONVERTOR_H
#define REMOTE_COMMUNICATION_CURL_ERROR_CONVERTOR_H

#include <cstdint>
#include <string>

namespace OHOS::NetStackExt::Rcp {
class CurlErrorConvertor {
public:
    static uint32_t ConvertErrorCode(uint32_t code);
    static std::string GetErrorString(uint32_t code);
};
} // namespace OHOS::NetStackExt::Rcp

#endif /* REMOTE_COMMUNICATION_CURL_ERROR_CONVERTOR_H */
