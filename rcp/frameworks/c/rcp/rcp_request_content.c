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

#include <stdbool.h>
#include <stdlib.h>

#include "rcp.h"
#include "rcp_hash_map.h"
#include "rcp_inner_types.h"
#include "rcp_log.h"
#include "securec.h"

Rcp_Form *HMS_Rcp_CreateForm(void)
{
    Rcp_Form *form = (Rcp_Form *)malloc(sizeof(Rcp_Form));
    if (form == NULL) {
        RCP_C_LOGE("failed to alloc memory for form");
        return NULL;
    }
    form->fields = HMS_Rcp_CreateMap();
    if (form->fields == NULL) {
        RCP_C_LOGE("failed to createMap for Rcp_Form");
        free(form);
        return NULL;
    }
    form->order.keys = NULL;
    form->order.size = 0;
    return form;
}

static void HMS_Rcp_DestroyFormValue(void *value)
{
    if (value == NULL) {
        return;
    }
    Rcp_FormFieldValue *formValue = (Rcp_FormFieldValue *)value;
    Rcp_FormFieldValue *next;
    while (formValue != NULL) {
        next = formValue->next;
        free(formValue);
        formValue = next;
    }
}

static void HMS_Rcp_CopyFormFieldValue(Rcp_FormFieldValue *newValue, const Rcp_FormFieldValue *value)
{
    newValue->type = value->type;
    newValue->data = value->data;
}

void HMS_Rcp_DestroyForm(Rcp_Form *form)
{
    if (form == NULL) {
        return;
    }
    if (form->fields != NULL) {
        HMS_Rcp_DestroyMapWithValue(form->fields, HMS_Rcp_DestroyFormValue);
        form->fields = NULL;
    }

    for (size_t i = 0; i < form->order.size; ++i) {
        free((void*)form->order.keys[i]);
    }
    free((void*)form->order.keys);
    form->order.keys = NULL;
    free(form);
}

static bool HMS_Rcp_FormFieldValueEquals(const Rcp_FormFieldValue *value, Rcp_FormFieldValue *exists)
{
    if (value->type != exists->type) {
        return false;
    }
    switch (value->type) {
        case RCP_FORM_VALUE_TYPE_BOOL:
            return value->data.varBool == exists->data.varBool;
        case RCP_FORM_VALUE_TYPE_DOUBLE:
            return value->data.varDouble == exists->data.varDouble;
        case RCP_FORM_VALUE_TYPE_STRING:
            return value->data.varStr.buffer == exists->data.varStr.buffer &&
                   value->data.varStr.length == exists->data.varStr.length;
        case RCP_FORM_VALUE_TYPE_INT32:
            return value->data.varInt32 == exists->data.varInt32;
        case RCP_FORM_VALUE_TYPE_INT64:
            return value->data.varInt64 == exists->data.varInt64;
        default:
            return false;
    }
}

uint32_t HMS_Rcp_SetFormValue(Rcp_Form *form, const char *key, const Rcp_FormFieldValue *value)
{
    if (form == NULL || form->fields == NULL || key == NULL || value == NULL) {
        return RCP_CODE_INVALID_PARAM;
    }
    Rcp_FormFieldValue *existValue = (Rcp_FormFieldValue *)HMS_Rcp_GetMapEntry(form->fields, key);
    Rcp_FormFieldValue *previous = existValue;
    while (existValue != NULL) {
        if (HMS_Rcp_FormFieldValueEquals(value, existValue)) {
            return RCP_CODE_SUCCESS;
        }
        previous = existValue;
        existValue = existValue->next;
    }

    Rcp_FormFieldValue *newValue = (Rcp_FormFieldValue *)calloc(1, sizeof(Rcp_FormFieldValue));
    if (newValue == NULL) {
        return RCP_CODE_NO_MEMORY;
    }
    HMS_Rcp_CopyFormFieldValue(newValue, value);

    if (previous == NULL) {
        uint32_t res = HMS_Rcp_PutMapEntry(form->fields, key, newValue);
        if (res != RCP_CODE_SUCCESS) {
            free(newValue);
        }
        return res;
    }
    previous->next = newValue;
    return RCP_CODE_SUCCESS;
}

Rcp_FormFieldValue *HMS_Rcp_GetFormValue(Rcp_Form *form, const char *key)
{
    if (form == NULL || form->fields == NULL || key == NULL) {
        return NULL;
    }
    return (Rcp_FormFieldValue *)HMS_Rcp_GetMapEntry(form->fields, key);
}

uint32_t HMS_Rcp_SafeCopyOneKey(char **keys, size_t copyingIndex, Rcp_FormOrder order)
{
    keys[copyingIndex] = strdup(order.keys[copyingIndex]);
    if (!keys[copyingIndex]) {
        for (size_t j = 0; j < copyingIndex; ++j) {
            free(keys[j]);
        }
        free(keys);
        return RCP_CODE_NO_MEMORY;
    }
    return RCP_CODE_SUCCESS;
}

uint32_t HMS_Rcp_SetFormOrder(Rcp_Form *form, Rcp_FormOrder order)
{
    if (!form || !order.keys || !order.size) {
        return RCP_CODE_PARAM_ERR;
    }

    Rcp_FormOrder newOrder;
    newOrder.size = order.size;
    char **keys = (char**)calloc(order.size, sizeof(char*));
    if (!keys) {
        RCP_C_LOGE("failed to malloc memory for form order keys!");
        return RCP_CODE_NO_MEMORY;
    }

    for (size_t copyingIndex = 0; copyingIndex < order.size; ++copyingIndex) {
        if (order.keys[copyingIndex]) {
            if (HMS_Rcp_SafeCopyOneKey(keys, copyingIndex, order) != RCP_CODE_SUCCESS) {
                RCP_C_LOGE("copy form key error!");
                return RCP_CODE_NO_MEMORY;
            }
        } else {
            keys[copyingIndex] = NULL;
        }
    }
    newOrder.keys = (const char * const *)keys;
    form->order = newOrder;
    return RCP_CODE_SUCCESS;
}

uint32_t HMS_Rcp_SetMultipartFormOrder(Rcp_MultipartForm *multipartForm, Rcp_FormOrder order)
{
    if (!multipartForm || !order.keys || !order.size) {
        return RCP_CODE_PARAM_ERR;
    }

    Rcp_FormOrder newOrder;
    newOrder.size = order.size;
    char **keys = (char**)calloc(order.size, sizeof(char*));
    if (!keys) {
        RCP_C_LOGE("failed to malloc memory for multipartForm order keys!");
        return RCP_CODE_NO_MEMORY;
    }

    for (size_t copyingIndex = 0; copyingIndex < order.size; ++copyingIndex) {
        if (order.keys[copyingIndex]) {
            if (HMS_Rcp_SafeCopyOneKey(keys, copyingIndex, order) != RCP_CODE_SUCCESS) {
                RCP_C_LOGE("copy multipart form key error!");
                return RCP_CODE_NO_MEMORY;
            }
        } else {
            keys[copyingIndex] = NULL;
        }
    }
    newOrder.keys = (const char * const *)keys;
    multipartForm->order = newOrder;
    return RCP_CODE_SUCCESS;
}

Rcp_MultipartForm *HMS_Rcp_CreateMultipartForm(void)
{
    Rcp_MultipartForm *multipartForm = (Rcp_MultipartForm *)malloc(sizeof(Rcp_MultipartForm));
    if (multipartForm == NULL) {
        RCP_C_LOGE("failed to alloc memory for multipartForm");
        return NULL;
    }
    multipartForm->fields = HMS_Rcp_CreateMap();
    if (multipartForm->fields == NULL) {
        RCP_C_LOGE("failed to createMap for Rcp_MultipartForm");
        free(multipartForm);
        return NULL;
    }
    multipartForm->order.keys = NULL;
    multipartForm->order.size = 0;

    return multipartForm;
}

static void HMS_Rcp_DestroyMultipartFormValue(void *value)
{
    if (value == NULL) {
        return;
    }
    Rcp_MultipartFormFieldValue *formValue = (Rcp_MultipartFormFieldValue *)value;
    Rcp_MultipartFormFieldValue *next;
    while (formValue != NULL) {
        next = formValue->next;
        free(formValue);
        formValue = next;
    }
}

void HMS_Rcp_DestroyMultipartForm(Rcp_MultipartForm *multipartForm)
{
    if (multipartForm == NULL) {
        return;
    }
    if (multipartForm->fields != NULL) {
        HMS_Rcp_DestroyMapWithValue(multipartForm->fields, HMS_Rcp_DestroyMultipartFormValue);
        multipartForm->fields = NULL;
    }

    for (size_t i = 0; i < multipartForm->order.size; ++i) {
        free((void*)multipartForm->order.keys[i]);
    }
    free((void*)multipartForm->order.keys);
    multipartForm->order.keys = NULL;
    free(multipartForm);
}

static bool HMS_Rcp_ContentOrPathOrCbEquals(const Rcp_ContentOrPathOrCallback *value,
                                            Rcp_ContentOrPathOrCallback *exists)
{
    if (value->type != exists->type) {
        return false;
    }
    switch (value->type) {
        case RCP_FILE_VALUE_TYPE_CONTENT:
            return value->data.content.buffer == exists->data.content.buffer &&
                   value->data.content.length == exists->data.content.length;
        case RCP_FILE_VALUE_TYPE_PATH:
            return strcmp(value->data.path, exists->data.path) == 0;
        case RCP_FILE_VALUE_TYPE_CALLBACK:
            return value->data.callback == exists->data.callback;
        default:
            return false;
    }
}

static bool HMS_Rcp_FormFieldFileValueEquals(const Rcp_FormFieldFileValue *value, Rcp_FormFieldFileValue *exists)
{
    if (strcmp(value->contentType, exists->contentType) != 0) {
        return false;
    }
    if (strcmp(value->remoteFileName, exists->remoteFileName) != 0) {
        return false;
    }
    return HMS_Rcp_ContentOrPathOrCbEquals(&value->contentOrPathOrCb, &exists->contentOrPathOrCb);
}

static bool HMS_Rcp_MultipartFormValueEquals(const Rcp_MultipartFormFieldValue *value,
                                             Rcp_MultipartFormFieldValue *exists)
{
    if (value->type != exists->type) {
        return false;
    }
    switch (value->type) {
        case RCP_TYPE_FORM_FIELD_VALUE:
            return HMS_Rcp_FormFieldValueEquals(&value->data.formValue, &exists->data.formValue);
        case RCP_TYPE_FORM_FIELD_FILE_VALUE:
            return HMS_Rcp_FormFieldFileValueEquals(&value->data.formFileValue, &exists->data.formFileValue);
        default:
            return false;
    }
}

static void HMS_Rcp_CopyContentOrPathOrCb(Rcp_ContentOrPathOrCallback *newValue,
                                          const Rcp_ContentOrPathOrCallback *value)
{
    newValue->type = value->type;
    switch (value->type) {
        case RCP_FILE_VALUE_TYPE_CONTENT:
            newValue->data.content = value->data.content;
            break;
        case RCP_FILE_VALUE_TYPE_PATH:
            if (strcpy_s(newValue->data.path, RCP_MAX_PATH_LEN, value->data.path) != 0) {
                RCP_C_LOGE("faile to copy path of Rcp_ContentOrPathOrCallback");
            }
            break;
        case RCP_FILE_VALUE_TYPE_CALLBACK:
            newValue->data.callback = value->data.callback;
            break;
        default:
            break;
    }
}

static void HMS_Rcp_CopyFormFieldFileValue(Rcp_FormFieldFileValue *newValue, const Rcp_FormFieldFileValue *value)
{
    if (strcpy_s(newValue->contentType, RCP_MAX_CONTENT_TYPE_LEN, value->contentType) != 0) {
        RCP_C_LOGE("failed to copy contentType of Rcp_FormFieldFileValue");
    }
    if (strcpy_s(newValue->remoteFileName, RCP_MAX_FILENAME_LEN, value->remoteFileName) != 0) {
        RCP_C_LOGE("failed to copy fileName of Rcp_FormFieldFileValue");
    }
    HMS_Rcp_CopyContentOrPathOrCb(&newValue->contentOrPathOrCb, &value->contentOrPathOrCb);
}

void HMS_Rcp_CopyMultipartFormValue(Rcp_MultipartFormFieldValue *newValue, const Rcp_MultipartFormFieldValue *value)
{
    newValue->type = value->type;
    switch (value->type) {
        case RCP_TYPE_FORM_FIELD_VALUE:
            HMS_Rcp_CopyFormFieldValue(&newValue->data.formValue, &value->data.formValue);
            break;
        case RCP_TYPE_FORM_FIELD_FILE_VALUE:
            HMS_Rcp_CopyFormFieldFileValue(&newValue->data.formFileValue, &value->data.formFileValue);
            break;
        default:
            break;
    }
}

uint32_t HMS_Rcp_SetMultipartFormValue(Rcp_MultipartForm *multipartForm, const char *key,
                                       const Rcp_MultipartFormFieldValue *value)
{
    if (multipartForm == NULL || multipartForm->fields == NULL || key == NULL || value == NULL) {
        return RCP_CODE_INVALID_PARAM;
    }
    Rcp_MultipartFormFieldValue *existValue =
        (Rcp_MultipartFormFieldValue *)HMS_Rcp_GetMapEntry(multipartForm->fields, key);
    Rcp_MultipartFormFieldValue *previous = existValue;
    while (existValue != NULL) {
        if (HMS_Rcp_MultipartFormValueEquals(value, existValue)) {
            return RCP_CODE_SUCCESS;
        }
        previous = existValue;
        existValue = existValue->next;
    }

    Rcp_MultipartFormFieldValue *newValue =
        (Rcp_MultipartFormFieldValue *)calloc(1, sizeof(Rcp_MultipartFormFieldValue));
    if (newValue == NULL) {
        return RCP_CODE_NO_MEMORY;
    }
    HMS_Rcp_CopyMultipartFormValue(newValue, value);

    if (previous == NULL) {
        uint32_t res = HMS_Rcp_PutMapEntry(multipartForm->fields, key, newValue);
        if (res != RCP_CODE_SUCCESS) {
            free(newValue);
        }
        return res;
    }
    previous->next = newValue;
    return RCP_CODE_SUCCESS;
}

Rcp_MultipartFormFieldValue *HMS_Rcp_GetMultipartFormValue(Rcp_MultipartForm *multipartForm, const char *key)
{
    if (multipartForm == NULL || multipartForm->fields == NULL || key == NULL) {
        return NULL;
    }
    return (Rcp_MultipartFormFieldValue *)HMS_Rcp_GetMapEntry(multipartForm->fields, key);
}