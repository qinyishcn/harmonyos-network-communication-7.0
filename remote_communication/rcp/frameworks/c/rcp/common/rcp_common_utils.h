/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef RCP_COMMON_UTILS_C_H
#define RCP_COMMON_UTILS_C_H

#include <string>
#include <optional>

inline std::string HMS_Rcp_ToString(const char *array)
{
    return array == NULL ? std::string() : std::string(array);
}

inline std::optional<std::string> HMS_Rcp_ToOptionalString(const char *array)
{
    return array == NULL ? std::nullopt : std::optional<std::string>(array);
}

#endif