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

#ifndef HUIO_PARSEJSON_H
#define HUIO_PARSEJSON_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <cJSON.h>

#ifdef __cplusplus
extern "C" {
#endif

char *convert_json_to_string(const cJSON *json, const char *key);

int convert_json_to_int(const cJSON *json, const char *key, int *value);

int convert_json_to_uint8_t(cJSON *json, const char *key, uint8_t *value);

int convert_json_to_uint16_t(cJSON *json, const char *key, uint16_t *value);

int convert_json_to_uint32_t(cJSON *json, const char *key, uint32_t *value);

int convert_json_to_bool(const cJSON *json, const char *key);

#ifdef __cplusplus
}
#endif

#endif