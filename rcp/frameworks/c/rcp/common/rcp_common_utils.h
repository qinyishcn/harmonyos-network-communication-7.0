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