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

#include "cJSON.h"
#include "securec.h"
#include "huio_consts.h"
#include "huio_log.h"
#include "huio_parsejson.h"

char *convert_json_to_string(const cJSON *json, const char *key)
{
    if (json == NULL) {
        UNIFORM_IO_LOG_WARN("Failed to get string value");
        return NULL;
    }
    cJSON *stringJson = cJSON_GetObjectItemCaseSensitive(json, key);
    if (stringJson == NULL) {
        return NULL;
    }
    if (!cJSON_IsString(stringJson)) {
        UNIFORM_IO_LOG_WARN("this value of key %s is not string", key);
        return NULL;
    }
    if (stringJson->valuestring == NULL) {
        UNIFORM_IO_LOG_WARN("this value of key %s is NULL", key);
        return NULL;
    }
    return strdup(stringJson->valuestring);
}

int convert_json_to_int(const cJSON *json, const char *key, int *value)
{
    if (json == NULL) {
        UNIFORM_IO_LOG_ERR("Failed to get int value");
        return CODE_INTERNAL_ERROR;
    }
    cJSON *intJson = cJSON_GetObjectItemCaseSensitive(json, key);
    if (intJson == NULL) {
        return CODE_INTERNAL_ERROR;
    }
    if (!cJSON_IsNumber(intJson)) {
        UNIFORM_IO_LOG_ERR("this value of key %s is not int", key);
        return CODE_INTERNAL_ERROR;
    }
    if ((intJson->valueint < 0)) {
        UNIFORM_IO_LOG_ERR("this value of key %s is NULL", key);
        return CODE_INTERNAL_ERROR;
    }
    *value = intJson->valueint;
    return CODE_SUCCESS;
}

int convert_json_to_uint8_t(cJSON *json, const char *key, uint8_t *value)
{
    int tmp;
    if (convert_json_to_int(json, key, &tmp) != CODE_SUCCESS) {
        return CODE_INTERNAL_ERROR;
    }
    if (tmp < 0 || tmp > UINT8_MAX) {
        UNIFORM_IO_LOG_ERR("invalid value %s > %d,", key, UINT8_MAX);
        return CODE_INTERNAL_ERROR;
    }
    *value = (uint8_t)tmp;
    return CODE_SUCCESS;
}

int convert_json_to_uint16_t(cJSON *json, const char *key, uint16_t *value)
{
    int tmp;
    if (convert_json_to_int(json, key, &tmp) != CODE_SUCCESS) {
        return CODE_INTERNAL_ERROR;
    }
    if (tmp < 0 || tmp > UINT16_MAX) {
        UNIFORM_IO_LOG_ERR("invalid value %s > %d,", key, UINT16_MAX);
        return CODE_INTERNAL_ERROR;
    }
    *value = (uint16_t)tmp;
    return CODE_SUCCESS;
}

int convert_json_to_uint32_t(cJSON *json, const char *key, uint32_t *value)
{
    int tmp;
    if (convert_json_to_int(json, key, &tmp) != CODE_SUCCESS) {
        return CODE_INTERNAL_ERROR;
    }
    if (tmp < 0) {
        UNIFORM_IO_LOG_ERR("invalid value %s > %d,", key, UINT32_MAX);
        return CODE_INTERNAL_ERROR;
    }
    *value = (uint32_t)tmp;
    return CODE_SUCCESS;
}

int convert_json_to_bool(const cJSON *json, const char *key)
{
    if (json == NULL) {
        UNIFORM_IO_LOG_ERR("failed to get bool value");
        return CODE_INTERNAL_ERROR;
    }
    cJSON *boolJson = cJSON_GetObjectItemCaseSensitive(json, key);
    if (boolJson == NULL) {
        return CODE_INTERNAL_ERROR;
    }
    if (!cJSON_IsBool(boolJson)) {
        UNIFORM_IO_LOG_ERR("the value of %s json is not bool", key);
        return CODE_INTERNAL_ERROR;
    }
    if (cJSON_IsTrue(boolJson)) {
        return 1;
    }
    return 0;
}