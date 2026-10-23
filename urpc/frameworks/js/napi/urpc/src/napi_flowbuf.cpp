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

#include "napi_flowbuf.h"
#include <bits/alltypes.h>
#include <cstdlib>
#include <cstring>
#include <string>
#include <map>
#include "securec.h"

namespace OHOS::NetStackExt::Flowbuf {

const std::string TYPE_STR = "type";
const std::string VALUE_STR = "value";
const std::string LENGTH_STR = "length";
const std::string CREATE_STR = "name";

std::unordered_map<std::string, FbType> gTypeMap = {
    {"UINT8", UINT8},
    {"UINT16", UINT16},
    {"UINT32", UINT32},
    {"UINT64", UINT64},
    {"INT8", INT8},
    {"INT16", INT16},
    {"INT32", INT32},
    {"INT64", INT64},
    {"BOOL", BOOL},
    {"FLOAT", FLOAT},
    {"DOUBLE", DOUBLE},
    {"STRING", STRING},
    {"BYTES", BYTES},
    {"MESSAGE", MESSAGE},
    {"REPEATED_UINT8", REPEATED_UINT8},
    {"REPEATED_UINT16", REPEATED_UINT16},
    {"REPEATED_UINT32", REPEATED_UINT32},
    {"REPEATED_UINT64", REPEATED_UINT64},
    {"REPEATED_INT8", REPEATED_INT8},
    {"REPEATED_INT16", REPEATED_INT16},
    {"REPEATED_INT32", REPEATED_INT32},
    {"REPEATED_INT64", REPEATED_INT64},
    {"REPEATED_BOOL", REPEATED_BOOL},
    {"REPEATED_FLOAT", REPEATED_FLOAT},
    {"REPEATED_DOUBLE", REPEATED_DOUBLE},
    {"REPEATED_STRING", REPEATED_STRING},
    {"REPEATED_BYTES", REPEATED_BYTES},
    {"REPEATED_MESSAGE", REPEATED_MESSAGE},
    {"ARRAY_UINT8", ARRAY_UINT8},
    {"ARRAY_UINT16", ARRAY_UINT16},
    {"ARRAY_UINT32", ARRAY_UINT32},
    {"ARRAY_UINT64", ARRAY_UINT64},
    {"ARRAY_INT8", ARRAY_INT8},
    {"ARRAY_INT16", ARRAY_INT16},
    {"ARRAY_INT32", ARRAY_INT32},
    {"ARRAY_INT64", ARRAY_INT64},
    {"ARRAY_BOOL", ARRAY_BOOL},
    {"ARRAY_FLOAT", ARRAY_FLOAT},
    {"ARRAY_DOUBLE", ARRAY_DOUBLE},
};

int32_t Serialize(napi_env env, napi_value object, uint8_t *&buffer, uint32_t &length)
{
    uint32_t totalSize = FB_HEADER_SIZE;
    int32_t ret = GetObjectBufferSize(env, object, totalSize);
    if (ret != 0) {
        return -1;
    }
    buffer = static_cast<uint8_t *>(calloc(1, totalSize));
    if (buffer == nullptr) {
        return -1;
    }
    length = totalSize;

    uint32_t offset = FB_HEADER_SIZE;
    WriteHeader(buffer, totalSize, offset);
    ret = WriteObjectToBuffer(env, object, buffer, offset);
    if (ret != 0) {
        free(buffer);
        buffer = nullptr;
        length = 0;
        return -1;
    }
    return 0;
}

int32_t Deserialize(napi_env env, napi_value obj, const uint8_t *buffer, uint32_t bufferLen)
{
    if (bufferLen < FB_HEADER_SIZE) {
        return -1;
    }
    uint8_t *data = const_cast<uint8_t *>(buffer);
    uint32_t totalLen = ReadScalarValue<uint32_t>(data, 0);
    if (totalLen > bufferLen) {
        return -1;
    }

    uint32_t rootHandle = ReadScalarValue<uint32_t>(data, ROOT_START);
    if (rootHandle > bufferLen - SIZEOF_MESSAGE_HEADER) {
        return -1;
    }
    return DeserializeObject(env, obj, data, bufferLen, rootHandle);
}

int32_t GetObjectBufferSize(napi_env env, napi_value object, uint32_t &totalSize)
{
    napi_status status;

    // get all member variable names of the TS object.
    napi_value memberNames;
    status = napi_get_property_names(env, object, &memberNames);
    if (status != napi_ok) {
        return -1;
    }

    // get the number of member variables.
    uint32_t count;
    status = napi_get_array_length(env, memberNames, &count);
    if (status != napi_ok) {
        return -1;
    }

    totalSize += SIZEOF_MESSAGE_HEADER;
    // traverse member variables
    for (uint32_t i = 0; i < count; ++i) {
        napi_value memberName;
        status = napi_get_element(env, memberNames, i, &memberName);
        if (status != napi_ok) {
            return -1;
        }

        napi_value member;
        napi_get_property(env, object, memberName, &member);

        napi_valuetype memberType;
        status = napi_typeof(env, member, &memberType);
        if (status != napi_ok || memberType != napi_object) {
            return -1;
        }
        
        int32_t ret = GetFieldObjectSize(env, member, totalSize);
        if (ret != 0) {
            return -1;
        }
    }
    return 0;
}

int32_t GetFieldObjectSize(napi_env env, napi_value member, uint32_t &totalSize)
{
    FbType label = GetFieldType(env, member);
    napi_value memberValue;
    napi_status status = napi_get_named_property(env, member, VALUE_STR.c_str(), &memberValue);
    if (status != napi_ok) {
        return -1;
    }
    switch (label) {
        case BOOL:
        case INT8:
        case UINT8: {
            totalSize += SIZEOF_INT8;
            break;
        }
        case INT16:
        case UINT16: {
            totalSize += SIZEOF_INT16;
            break;
        }
        case INT32:
        case UINT32:
        case FLOAT: {
            totalSize += SIZEOF_INT32;
            break;
        }
        case INT64:
        case UINT64:
        case DOUBLE: {
            totalSize += SIZEOF_INT64;
            break;
        }
        case STRING: {
            GetStringBufferSize(env, memberValue, totalSize);
            totalSize += SIZEOF_OBJECT;
            break;
        }
        case BYTES: {
            GetBytesBufferSize(env, memberValue, totalSize);
            totalSize += SIZEOF_OBJECT;
            break;
        }
        case MESSAGE: {
            napi_value allProperty;
            status = napi_get_property_names(env, memberValue, &allProperty);
            if (status != napi_ok) { // When value is null
                totalSize += SIZEOF_OBJECT;
                return 0;
            }
            
            if (GetObjectBufferSize(env, memberValue, totalSize) != 0) {
                return -1;
            }
            totalSize += SIZEOF_OBJECT;
            break;
        }
        case ARRAY_BOOL: {
            totalSize += SIZEOF_BOOL * GetArraySize(env, member);
            break;
        }
        case ARRAY_UINT8:
        case ARRAY_INT8: {
            totalSize += SIZEOF_INT8 * GetArraySize(env, member);
            break;
        }
        case ARRAY_INT16:
        case ARRAY_UINT16: {
            totalSize += SIZEOF_INT16 * GetArraySize(env, member);
            break;
        }
        case ARRAY_INT32:
        case ARRAY_UINT32:
        case ARRAY_FLOAT: {
            totalSize += SIZEOF_INT32 * GetArraySize(env, member);
            break;
        }
        case ARRAY_INT64:
        case ARRAY_UINT64:
        case ARRAY_DOUBLE: {
            totalSize += SIZEOF_INT64 * GetArraySize(env, member);
            break;
        }
        case REPEATED_BOOL:
        case REPEATED_INT8:
        case REPEATED_UINT8: {
            uint32_t size = GetRepeatedSize(env, memberValue);
            totalSize += SIZEOF_HANDLE;
            if (size != 0) {
                totalSize += SIZEOF_OBJECT + SIZEOF_INT8 * size;
            }
            break;
        }
        case REPEATED_INT16:
        case REPEATED_UINT16: {
            uint32_t size = GetRepeatedSize(env, memberValue);
            totalSize += SIZEOF_HANDLE;
            if (size != 0) {
                totalSize += SIZEOF_OBJECT + SIZEOF_INT16 * size;
            }
            break;
        }
        case REPEATED_INT32:
        case REPEATED_UINT32:
        case REPEATED_FLOAT: {
            uint32_t size = GetRepeatedSize(env, memberValue);
            totalSize += SIZEOF_HANDLE;
            if (size != 0) {
                totalSize += SIZEOF_OBJECT + SIZEOF_INT32 * size;
            }
            break;
        }
        case REPEATED_INT64:
        case REPEATED_UINT64:
        case REPEATED_DOUBLE: {
            uint32_t size = GetRepeatedSize(env, memberValue);
            totalSize += SIZEOF_HANDLE;
            if (size != 0) {
                totalSize += SIZEOF_OBJECT + SIZEOF_INT64 * size;
            }
            break;
        }
        case REPEATED_STRING: {
            uint32_t strVecSize = GetRepeatedSize(env, memberValue);
            for (uint32_t i = 0; i < strVecSize; i++) {
                napi_value element = GetArrayElement(env, memberValue, i);
                GetStringBufferSize(env, element, totalSize);
            }
            totalSize += SIZEOF_HANDLE;
            if (strVecSize != 0) {
                totalSize += SIZEOF_OBJECT + SIZEOF_HANDLE * strVecSize;
            }
            break;
        }
        case REPEATED_BYTES: {
            uint32_t bytesVecSize = GetRepeatedSize(env, memberValue);
            for (uint32_t i = 0; i < bytesVecSize; i++) {
                napi_value element = GetArrayElement(env, memberValue, i);
                GetBytesBufferSize(env, element, totalSize);
            }
            totalSize += SIZEOF_HANDLE;
            if (bytesVecSize != 0) {
                totalSize += SIZEOF_OBJECT + SIZEOF_HANDLE * bytesVecSize;
            }
            break;
        }
        case REPEATED_MESSAGE: {
            uint32_t msgVecSize = GetRepeatedSize(env, memberValue);
            for (uint32_t i = 0; i < msgVecSize; i++) {
                napi_value element = GetArrayElement(env, memberValue, i);
                int32_t ret = GetObjectBufferSize(env, element, totalSize);
                if (ret != 0) {
                    return -1;
                }
            }
            totalSize += SIZEOF_HANDLE;
            if (msgVecSize != 0) {
                totalSize += SIZEOF_OBJECT + SIZEOF_HANDLE * msgVecSize;
            }
            break;
        }
        default:
            return -1;
    }
    return 0;
}

void GetStringBufferSize(napi_env env, napi_value object, uint32_t &totalSize)
{
    size_t strSize;
    napi_get_value_string_utf8(env, object, NULL, 0, &strSize);
    totalSize += SIZEOF_HANDLE + strSize + 1;
}

void GetBytesBufferSize(napi_env env, napi_value object, uint32_t &totalSize)
{
    size_t strSize;
    napi_get_value_string_utf8(env, object, NULL, 0, &strSize);
    totalSize += SIZEOF_HANDLE + strSize;
}

// message layout + data layout
int32_t WriteObjectToBuffer(napi_env env, napi_value object, uint8_t *buffer, uint32_t &offset)
{
    napi_status status;

    // get all member variable names of the TS object.
    napi_value memberNames;
    status = napi_get_property_names(env, object, &memberNames);
    if (status != napi_ok) {
        return 1;
    }

    // get the number of member variables.
    uint32_t count;
    status = napi_get_array_length(env, memberNames, &count);
    if (status != napi_ok) {
        return -1;
    }

    uint32_t msgBodySize = 0;
    // traverse member variables to get message body size
    for (uint32_t i = 0; i < count; ++i) {
        napi_value memberName;
        status = napi_get_element(env, memberNames, i, &memberName);
        if (status != napi_ok) {
            return -1;
        }

        napi_value member;
        napi_get_property(env, object, memberName, &member);

        napi_valuetype memberType;
        status = napi_typeof(env, member, &memberType);
        if (status != napi_ok || memberType != napi_object) {
            return -1;
        }
        int32_t fieldSize = GetFieldSize(env, member);
        if (fieldSize == 0) {
            return -1;
        }
        msgBodySize += fieldSize;
    }
    *static_cast<uint32_t *>(static_cast<void *>(buffer + offset)) = SIZEOF_MESSAGE_HEADER + msgBodySize;
    *static_cast<uint32_t *>(static_cast<void *>(buffer + offset + ROOT_START)) = offset;
    offset += SIZEOF_MESSAGE_HEADER;

    // traverse member variables to write field and variable data
    uint32_t msgDataOffset = offset + msgBodySize;
    for (uint32_t i = 0; i < count; ++i) {
        napi_value memberName;
        status = napi_get_element(env, memberNames, i, &memberName);
        if (status != napi_ok) {
            return -1;
        }

        napi_value member;
        napi_get_property(env, object, memberName, &member);

        napi_valuetype memberType;
        status = napi_typeof(env, member, &memberType);
        if (status != napi_ok || memberType != napi_object) {
            return -1;
        }

        int32_t ret = WriteData(env, member, buffer, offset, msgDataOffset);
        if (ret != 0) {
            return -1;
        }
    }
    offset = msgDataOffset;
    return 0;
}

void WriteHeader(uint8_t *buffer, uint32_t totalSize, uint32_t rootHandle)
{
    *static_cast<uint32_t *>(static_cast<void *>(buffer)) = totalSize;
    *static_cast<uint32_t *>(static_cast<void *>(buffer + ROOT_START)) = rootHandle;
}

uint32_t GetFieldSize(napi_env env, napi_value member)
{
    napi_status status;
    napi_value dataValue;
    status = napi_get_named_property(env, member, VALUE_STR.c_str(), &dataValue);
    if (status != napi_ok) {
        return 0;
    }

    FbType label = GetFieldType(env, member);
    switch (label) {
        case BOOL:
        case UINT8:
        case INT8:
            return SIZEOF_INT8;
        case UINT16:
        case INT16:
            return SIZEOF_INT16;
        case UINT32:
        case INT32:
        case FLOAT:
            return SIZEOF_INT32;
        case UINT64:
        case INT64:
        case DOUBLE:
            return SIZEOF_INT64;
        case ARRAY_BOOL:
        case ARRAY_UINT8:
        case ARRAY_INT8:
            return SIZEOF_INT8 * GetArraySize(env, member);
        case ARRAY_UINT16:
        case ARRAY_INT16:
            return SIZEOF_INT16 * GetArraySize(env, member);
        case ARRAY_UINT32:
        case ARRAY_INT32:
        case ARRAY_FLOAT:
            return SIZEOF_INT32 * GetArraySize(env, member);
        case ARRAY_UINT64:
        case ARRAY_INT64:
        case ARRAY_DOUBLE:
            return SIZEOF_INT64 * GetArraySize(env, member);
        case REPEATED_BOOL:
        case REPEATED_UINT8:
        case REPEATED_INT8:
        case REPEATED_UINT16:
        case REPEATED_INT16:
        case REPEATED_UINT32:
        case REPEATED_INT32:
        case REPEATED_UINT64:
        case REPEATED_INT64:
        case REPEATED_FLOAT:
        case REPEATED_DOUBLE:
        case STRING:
        case BYTES:
        case MESSAGE:
        case REPEATED_STRING:
        case REPEATED_BYTES:
        case REPEATED_MESSAGE:
            return SIZEOF_OBJECT;
        default:
            return 0;
    }
}

int32_t WriteData(napi_env env, napi_value member, uint8_t *buffer, uint32_t &offset, uint32_t &dataOffset)
{
    napi_status status;
    napi_value memberValue;
    status = napi_get_named_property(env, member, VALUE_STR.c_str(), &memberValue);
    if (status != napi_ok) {
        return -1;
    }

    FbType label = GetFieldType(env, member);
    switch (label) {
        case BOOL: {
            WriteBool(env, memberValue, buffer, offset);
            break;
        }
        case INT8: {
            WriteScalar<int8_t>(env, memberValue, buffer, offset);
            break;
        }
        case UINT8: {
            WriteScalar<uint8_t>(env, memberValue, buffer, offset);
            break;
        }
        case INT16: {
            WriteScalar<int16_t>(env, memberValue, buffer, offset);
            break;
        }
        case UINT16: {
            WriteScalar<uint16_t>(env, memberValue, buffer, offset);
            break;
        }
        case INT32: {
            WriteScalar<int32_t>(env, memberValue, buffer, offset);
            break;
        }
        case UINT32: {
            WriteScalar<uint32_t>(env, memberValue, buffer, offset);
            break;
        }
        case INT64: {
            return WriteInt64(env, memberValue, buffer, offset);
        }
        case UINT64: {
            return WriteUint64(env, memberValue, buffer, offset);
        }
        case FLOAT: {
            WriteScalar<float>(env, memberValue, buffer, offset);
            break;
        }
        case DOUBLE: {
            WriteScalar<double>(env, memberValue, buffer, offset);
            break;
        }
        case ARRAY_BOOL: {
            WriteArrBool(env, member, buffer, offset);
            break;
        }
        case ARRAY_INT8: {
            WriteArrScalar<int8_t>(env, member, buffer, offset);
            break;
        }
        case ARRAY_UINT8: {
            WriteArrScalar<uint8_t>(env, member, buffer, offset);
            break;
        }
        case ARRAY_INT16: {
            WriteArrScalar<int16_t>(env, member, buffer, offset);
            break;
        }
        case ARRAY_UINT16: {
            WriteArrScalar<uint16_t>(env, member, buffer, offset);
            break;
        }
        case ARRAY_INT32: {
            WriteArrScalar<int32_t>(env, member, buffer, offset);
            break;
        }
        case ARRAY_UINT32: {
            WriteArrScalar<uint32_t>(env, member, buffer, offset);
            break;
        }
        case ARRAY_INT64: {
            return WriteArrInt64(env, member, buffer, offset);
        }
        case ARRAY_UINT64: {
            return WriteArrUint64(env, member, buffer, offset);
        }
        case ARRAY_FLOAT: {
            WriteArrScalar<float>(env, member, buffer, offset);
            break;
        }
        case ARRAY_DOUBLE: {
            WriteArrScalar<double>(env, member, buffer, offset);
            break;
        }
        case REPEATED_BOOL: {
            uint32_t handle = WriteRepeatedBool(env, memberValue, buffer, dataOffset);
            WriteHandleOffset(buffer, offset, handle);
            break;
        }
        case REPEATED_INT8: {
            uint32_t handle = WriteRepeatedScalar<int8_t>(env, memberValue, buffer, dataOffset);
            WriteHandleOffset(buffer, offset, handle);
            break;
        }
        case REPEATED_UINT8: {
            uint32_t handle = WriteRepeatedScalar<uint8_t>(env, memberValue, buffer, dataOffset);
            WriteHandleOffset(buffer, offset, handle);
            break;
        }
        case REPEATED_INT16: {
            uint32_t handle = WriteRepeatedScalar<int16_t>(env, memberValue, buffer, dataOffset);
            WriteHandleOffset(buffer, offset, handle);
            break;
        }
        case REPEATED_UINT16: {
            uint32_t handle = WriteRepeatedScalar<uint16_t>(env, memberValue, buffer, dataOffset);
            WriteHandleOffset(buffer, offset, handle);
            break;
        }
        case REPEATED_INT32: {
            uint32_t handle = WriteRepeatedScalar<int32_t>(env, memberValue, buffer, dataOffset);
            WriteHandleOffset(buffer, offset, handle);
            break;
        }
        case REPEATED_UINT32: {
            uint32_t handle = WriteRepeatedScalar<uint32_t>(env, memberValue, buffer, dataOffset);
            WriteHandleOffset(buffer, offset, handle);
            break;
        }
        case REPEATED_INT64: {
            uint32_t handle = WriteRepeatedInt64(env, memberValue, buffer, dataOffset);
            WriteHandleOffset(buffer, offset, handle);
            break;
        }
        case REPEATED_UINT64: {
            uint32_t handle = WriteRepeatedUint64(env, memberValue, buffer, dataOffset);
            WriteHandleOffset(buffer, offset, handle);
            break;
        }
        case REPEATED_FLOAT: {
            uint32_t handle = WriteRepeatedScalar<float>(env, memberValue, buffer, dataOffset);
            WriteHandleOffset(buffer, offset, handle);
            break;
        }
        case REPEATED_DOUBLE: {
            uint32_t handle = WriteRepeatedScalar<double>(env, memberValue, buffer, dataOffset);
            WriteHandleOffset(buffer, offset, handle);
            break;
        }
        case STRING: {
            uint32_t handle = WriteString(env, memberValue, buffer, dataOffset);
            WriteHandleOffset(buffer, offset, handle);
            break;
        }
        case REPEATED_STRING: {
            uint32_t handle = WriteRepeatedString(env, memberValue, buffer, dataOffset);
            WriteHandleOffset(buffer, offset, handle);
            break;
        }
        case BYTES: {
            uint32_t handle = WriteBytes(env, memberValue, buffer, dataOffset);
            WriteHandleOffset(buffer, offset, handle);
            break;
        }
        case REPEATED_BYTES: {
            uint32_t handle = WriteRepeatedBytes(env, memberValue, buffer, dataOffset);
            WriteHandleOffset(buffer, offset, handle);
            break;
        }
        case MESSAGE: {
            int64_t objectHandle = WriteObject(env, memberValue, buffer, dataOffset);
            if (objectHandle < 0) {
                return -1;
            }
            WriteHandleOffset(buffer, offset, static_cast<uint32_t>(objectHandle));
            break;
        }
        case REPEATED_MESSAGE: {
            int64_t handle = WriteRepeatedObject(env, memberValue, buffer, dataOffset);
            if (handle < 0) {
                return -1;
            }
            WriteHandleOffset(buffer, offset, static_cast<uint32_t>(handle));
            break;
        }
        default:
            return -1;
    }
    return 0;
}

void WriteBool(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &offset)
{
    bool value;
    napi_get_value_bool(env, memberValue, &value);
    *static_cast<uint8_t *>(static_cast<void *>(buffer + offset)) = value;
    offset += SIZEOF_BOOL;
}

void WriteArrBool(napi_env env, napi_value member, uint8_t *buffer, uint32_t &offset)
{
    uint32_t capacity = GetArraySize(env, member);
    napi_value memberValue;
    napi_get_named_property(env, member, VALUE_STR.c_str(), &memberValue);
    uint32_t length = GetRepeatedSize(env, memberValue);
    if (length > capacity) {
            length = capacity;
    }
    for (uint32_t i = 0; i < length; i++) {
        napi_value element = GetArrayElement(env, memberValue, i);
        WriteBool(env, element, buffer, offset);
    }
    offset += (capacity - length) * SIZEOF_BOOL;
}

uint32_t WriteRepeatedBool(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset)
{
    uint32_t size = GetRepeatedSize(env, memberValue);
    if (size == 0) {
        return 0;
    }

    uint32_t head = dataOffset;
    *static_cast<uint32_t *>(static_cast<void *>(buffer + dataOffset)) = size;
    dataOffset += SIZEOF_OBJECT;
    for (uint32_t i = 0; i < size; i++) {
        napi_value element = GetArrayElement(env, memberValue, i);
        WriteBool(env, element, buffer, dataOffset);
    }
    return head;
}

int32_t WriteInt64(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &offset)
{
    int64_t value;
    bool flag;
    napi_get_value_bigint_int64(env, memberValue, &value, &flag);
    if (!flag) {
        return -1;
    }
    *static_cast<int64_t *>(static_cast<void *>(buffer + offset)) = value;
    offset += SIZEOF_INT64;
    return 0;
}

int32_t WriteUint64(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &offset)
{
    uint64_t value;
    bool flag;
    napi_get_value_bigint_uint64(env, memberValue, &value, &flag);
    if (!flag) {
        return -1;
    }
    *static_cast<uint64_t *>(static_cast<void *>(buffer + offset)) = value;
    offset += SIZEOF_UINT64;
    return 0;
}

int32_t WriteArrInt64(napi_env env, napi_value member, uint8_t *buffer, uint32_t &offset)
{
    return WriteArrBigInt(env, member, buffer, offset, WriteInt64);
}

uint32_t WriteRepeatedInt64(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset)
{
    return WriteRepeatedBigInt(env, memberValue, buffer, dataOffset, WriteInt64);
}

int32_t WriteArrUint64(napi_env env, napi_value member, uint8_t *buffer, uint32_t &offset)
{
    return WriteArrBigInt(env, member, buffer, offset, WriteUint64);
}

uint32_t WriteRepeatedUint64(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset)
{
    return WriteRepeatedBigInt(env, memberValue, buffer, dataOffset, WriteUint64);
}

int32_t WriteArrBigInt(napi_env env, napi_value member, uint8_t *buffer, uint32_t &offset, WriteBigInt writeBigInt)
{
    uint32_t capacity = GetArraySize(env, member);
    napi_value memberValue;
    napi_get_named_property(env, member, "value", &memberValue);
    uint32_t length = GetRepeatedSize(env, memberValue);
    if (length > capacity) {
        length = capacity;
    }
    for (uint32_t i = 0; i < length; i++) {
        napi_value element = GetArrayElement(env, memberValue, i);
        if (writeBigInt(env, element, buffer, offset) != 0) {
            return -1;
        }
    }
    offset += (capacity - length) * sizeof(int64_t);
    return 0;
}

uint32_t WriteRepeatedBigInt(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset,
    WriteBigInt writeBigInt)
{
    uint32_t size = GetRepeatedSize(env, memberValue);
    if (size == 0) {
        return 0;
    }

    uint32_t head = dataOffset;
    *static_cast<uint32_t *>(static_cast<void *>(buffer + dataOffset)) = size;
    dataOffset += SIZEOF_OBJECT;
    for (uint32_t i = 0; i < size; i++) {
        napi_value element = GetArrayElement(env, memberValue, i);
        if (writeBigInt(env, element, buffer, dataOffset) != 0) {
            return 0;
        }
    }
    return head;
}

uint32_t WriteString(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset)
{
    uint32_t head = dataOffset;
    size_t strSize;
    napi_get_value_string_utf8(env, memberValue, NULL, 0, &strSize);
    std::string str(strSize + 1, 0);
    napi_get_value_string_utf8(env, memberValue, const_cast<char *>(str.c_str()), strSize + 1, &strSize);
    *static_cast<uint32_t *>(static_cast<void *>(buffer + dataOffset)) = strSize + 1;
    dataOffset += SIZEOF_HANDLE;
    if (memcpy_s(buffer + dataOffset, strSize, str.c_str(), strSize) != EOK) {
        return 0;
    }
    dataOffset += strSize;
    *(buffer + dataOffset) = 0;
    dataOffset += 1;

    return head;
}

uint32_t WriteRepeatedString(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset)
{
    uint32_t size = GetRepeatedSize(env, memberValue);
    if (size == 0) {
        return 0;
    }

    uint32_t head = dataOffset;
    *static_cast<uint32_t *>(static_cast<void *>(buffer + dataOffset)) = size;
    dataOffset += SIZEOF_OBJECT;

    uint32_t strDataOffset = dataOffset + size * SIZEOF_HANDLE;
    for (uint32_t i = 0; i < size; i++) {
        napi_value element = GetArrayElement(env, memberValue, i);
        uint32_t handle = WriteString(env, element, buffer, strDataOffset);
        WriteHandleOffset(buffer, dataOffset, handle); // write str handle in vector
    }
    dataOffset = strDataOffset;
    return head;
}

uint32_t WriteBytes(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset)
{
    uint32_t head = dataOffset;
    size_t strSize;
    napi_get_value_string_utf8(env, memberValue, NULL, 0, &strSize);
    std::string str(strSize + 1, 0);
    napi_get_value_string_utf8(env, memberValue, const_cast<char *>(str.c_str()), strSize + 1, &strSize);
    *static_cast<uint32_t *>(static_cast<void *>(buffer + dataOffset)) = strSize;
    dataOffset += SIZEOF_HANDLE;
    if (memcpy_s(buffer + dataOffset, strSize, str.c_str(), strSize) != EOK) {
        return 0;
    }
    dataOffset += strSize;

    return head;
}

uint32_t WriteRepeatedBytes(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset)
{
    uint32_t size = GetRepeatedSize(env, memberValue);
    if (size == 0) {
        return 0;
    }
    
    uint32_t head = dataOffset;
    *static_cast<uint32_t *>(static_cast<void *>(buffer + dataOffset)) = size;
    dataOffset += SIZEOF_OBJECT;

    uint32_t strDataOffset = dataOffset + size * SIZEOF_OBJECT;
    for (uint32_t i = 0; i < size; i++) {
        napi_value element = GetArrayElement(env, memberValue, i);
        uint32_t handle = WriteBytes(env, element, buffer, strDataOffset);
        WriteHandleOffset(buffer, dataOffset, handle);
    }
    dataOffset = strDataOffset;
    return head;
}

int64_t WriteObject(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset)
{
    int64_t head = static_cast<int64_t>(dataOffset);
    int32_t ret = WriteObjectToBuffer(env, memberValue, buffer, dataOffset);
    if (ret == 1) {
        return 0;
    } else if (ret < 0) {
        return ret;
    }
    return head;
}

int64_t WriteRepeatedObject(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset)
{
    uint32_t size = GetRepeatedSize(env, memberValue);
    if (size == 0) {
        return 0;
    }
    
    uint32_t head = dataOffset;
    *static_cast<uint32_t *>(static_cast<void *>(buffer + dataOffset)) = size;
    dataOffset += SIZEOF_OBJECT;

    uint32_t objDataOffset = dataOffset + size * SIZEOF_OBJECT;
    for (uint32_t i = 0; i < size; i++) {
        napi_value element = GetArrayElement(env, memberValue, i);
        int64_t handle = WriteObject(env, element, buffer, objDataOffset);
        if (handle < 0) {
            return handle;
        }
        WriteHandleOffset(buffer, dataOffset, static_cast<uint32_t>(handle));
    }
    dataOffset = objDataOffset;
    return head;
}

void WriteHandleOffset(uint8_t *buffer, uint32_t &offset, uint32_t handle)
{
    *static_cast<uint32_t *>(static_cast<void *>(buffer + offset)) = handle;
    offset += SIZEOF_HANDLE;
}

napi_value GetArrayElement(napi_env env, napi_value array, uint32_t index)
{
    napi_value element;
    napi_get_element(env, array, index, &element);
    return element;
}

uint32_t GetArraySize(napi_env env, napi_value array)
{
    napi_value arrayLen;
    napi_status status = napi_get_named_property(env, array, LENGTH_STR.c_str(), &arrayLen);
    if (status != napi_ok) {
        return 0;
    }
    uint32_t length;
    status = napi_get_value_uint32(env, arrayLen, &length);
    if (status != napi_ok) {
        return 0;
    }
    
    return length;
}

uint32_t GetRepeatedSize(napi_env env, napi_value repeatedValue)
{
    uint32_t size;
    napi_get_array_length(env, repeatedValue, &size);
    return size;
}

int32_t DeserializeObject(napi_env env, napi_value obj, uint8_t *buffer, uint32_t bufferLen, uint32_t offset)
{
    napi_status status{};
    napi_valuetype valueType{};
    status = napi_typeof(env, obj, &valueType);
    if (status != napi_ok || valueType != napi_object) {
        return -1;
    }

    napi_value memberNames = nullptr;
    status = napi_get_property_names(env, obj, &memberNames);
    if (status != napi_ok) {
        return -1;
    }

    uint32_t memberCount;
    status = napi_get_array_length(env, memberNames, &memberCount);
    if (status != napi_ok) {
        return -1;
    }

    uint32_t memberOffset = offset + SIZEOF_MESSAGE_HEADER;
    for (uint32_t i = 0; i < memberCount; i++) {
        napi_value memberName;
        status = napi_get_element(env, memberNames, i, &memberName);
        if (status != napi_ok) {
            return -1;
        }

        napi_value member;
        status = napi_get_property(env, obj, memberName, &member);
        if (status != napi_ok) {
            return -1;
        }

        FbType fieldType = GetFieldType(env, member);
        if (fieldType <= FB_TYPE_INVALID || fieldType >= FB_TYPE_MAX) {
            return -1;
        } else if (fieldType <= FbType::MESSAGE) {
            int ret = DeserializeSingleMember(env, member, fieldType, buffer, bufferLen, memberOffset, obj);
            if (ret != 0) {
                return ret;
            }
        } else if (fieldType <= FbType::REPEATED_MESSAGE) {
            if (memberOffset + sizeof(handle) > bufferLen) {
                return -1;
            }
            int ret = DeserializeRepeatedMember(env, member, fieldType, buffer, bufferLen, memberOffset, obj);
            if (ret != 0) {
                return ret;
            }
        } else {
            napi_value arrayLen;
            status = napi_get_named_property(env, member, LENGTH_STR.c_str(), &arrayLen);
            if (status != napi_ok) {
                return -1;
            }
            uint32_t length;
            status = napi_get_value_uint32(env, arrayLen, &length);
            if (status != napi_ok) {
                return -1;
            }
            int ret = DeserializeArrayMember(env, member, fieldType, length, buffer, bufferLen, memberOffset, obj);
            if (ret != 0) {
                return ret;
            }
        }
    }
    return 0;
}

int32_t DeserializeSingleMember(napi_env env, napi_value &member, FbType fieldType, uint8_t *buffer, uint32_t bufferLen,
                                uint32_t &offset, napi_value parent)
{
    napi_status status{};
    napi_value value = nullptr;
    switch (fieldType) {
        case UINT8: {
            if (offset > bufferLen - sizeof(uint8_t)) {
                return -1;
            }
            uint8_t data = ReadScalarValue<uint8_t>(buffer, offset);
            status = napi_create_uint32(env, data, &value);
            if (status != napi_ok) {
                return -1;
            }
            offset += sizeof(uint8_t);
            break;
        }
        case UINT16: {
            if (offset > bufferLen - sizeof(uint16_t)) {
                return -1;
            }
            uint16_t data = ReadScalarValue<uint16_t>(buffer, offset);
            status = napi_create_uint32(env, data, &value);
            if (status != napi_ok) {
                return -1;
            }
            offset += sizeof(uint16_t);
            break;
        }
        case UINT32: {
            if (offset > bufferLen - sizeof(uint32_t)) {
                return -1;
            }
            uint32_t data = ReadScalarValue<uint32_t>(buffer, offset);
            status = napi_create_uint32(env, data, &value);
            if (status != napi_ok) {
                return -1;
            }
            offset += sizeof(uint32_t);
            break;
        }
        case UINT64: {
            if (offset > bufferLen - sizeof(uint64_t)) {
                return -1;
            }
            uint64_t data = ReadScalarValue<uint64_t>(buffer, offset);
            status = napi_create_bigint_uint64(env, data, &value);
            if (status != napi_ok) {
                return -1;
            }
            offset += sizeof(uint64_t);
            break;
        }
        case INT8: {
            if (offset > bufferLen - sizeof(int8_t)) {
                return -1;
            }
            int8_t data = ReadScalarValue<int8_t>(buffer, offset);
            status = napi_create_int32(env, data, &value);
            if (status != napi_ok) {
                return -1;
            }
            offset += sizeof(int8_t);
            break;
        }
        case INT16: {
            if (offset > bufferLen - sizeof(int16_t)) {
                return -1;
            }
            int16_t data = ReadScalarValue<int16_t>(buffer, offset);
            status = napi_create_int32(env, data, &value);
            if (status != napi_ok) {
                return -1;
            }
            offset += sizeof(int16_t);
            break;
        }
        case INT32: {
            if (offset > bufferLen - sizeof(int32_t)) {
                return -1;
            }
            int32_t data = ReadScalarValue<int32_t>(buffer, offset);
            status = napi_create_int32(env, data, &value);
            if (status != napi_ok) {
                return -1;
            }
            offset += sizeof(int32_t);
            break;
        }
        case INT64: {
            if (offset > bufferLen - sizeof(int64_t)) {
                return -1;
            }
            int64_t data = ReadScalarValue<int64_t>(buffer, offset);
            status = napi_create_bigint_int64(env, data, &value);
            if (status != napi_ok) {
                return -1;
            }
            offset += sizeof(int64_t);
            break;
        }
        case BOOL: {
            if (offset > bufferLen - sizeof(uint8_t)) {
                return -1;
            }
            uint8_t data = ReadScalarValue<uint8_t>(buffer, offset);
            status = napi_get_boolean(env, data, &value);
            if (status != napi_ok) {
                return -1;
            }
            offset += sizeof(uint8_t);
            break;
        }
        case FLOAT: {
            if (offset > bufferLen - sizeof(float)) {
                return -1;
            }
            float data = ReadScalarValue<float>(buffer, offset);
            status = napi_create_double(env, data, &value);
            if (status != napi_ok) {
                return -1;
            }
            offset += sizeof(float);
            break;
        }
        case DOUBLE: {
            if (offset > bufferLen - sizeof(double)) {
                return -1;
            }
            double data = ReadScalarValue<double>(buffer, offset);
            status = napi_create_double(env, data, &value);
            if (status != napi_ok) {
                return -1;
            }
            offset += sizeof(double);
            break;
        }
        case STRING: {
            if (offset > bufferLen - sizeof(handle)) {
                return -1;
            }
            std::string data;
            if (ReadStringValue(buffer, bufferLen, offset, data) != 0) {
                return -1;
            }
            status = napi_create_string_utf8(env, data.c_str(), data.length(), &value);
            if (status != napi_ok) {
                return -1;
            }
            offset += sizeof(handle);
            break;
        }
        case BYTES: {
            if (offset > bufferLen - sizeof(handle)) {
                return -1;
            }
            std::string data;
            if (ReadBytesValue(buffer, bufferLen, offset, data) != 0) {
                return -1;
            }
            status = napi_create_string_utf8(env, data.c_str(), data.length(), &value);
            if (status != napi_ok) {
                return -1;
            }
            offset += sizeof(handle);
            break;
        }
        case MESSAGE: {
            if (offset > bufferLen - sizeof(handle)) {
                return -1;
            }

            uint32_t msgHandle = ReadScalarValue<uint32_t>(buffer, offset);
            if (msgHandle == 0) {
                offset += sizeof(handle);
                return 0;
            }
            std::string funcName = GetCreateFunctionName(env, member);
            if (funcName.empty()) {
                return -1;
            }
            napi_value newObj = CreateArktsObject(env, parent, funcName);
            if (newObj == nullptr) {
                return -1;
            }
            int ret = DeserializeObject(env, newObj, buffer, bufferLen, msgHandle);
            if (ret != 0) {
                return ret;
            }
            status = napi_set_named_property(env, member, VALUE_STR.c_str(), newObj);
            if (status != napi_ok) {
                return -1;
            }
            offset += sizeof(handle);
            break;
        }
        default: {
            return -1;
        }
    }
    if (fieldType != MESSAGE) {
        status = napi_set_named_property(env, member, VALUE_STR.c_str(), value);
        if (status != napi_ok) {
            return -1;
        }
    }
    return 0;
}

int32_t DeserializeRepeatedMember(napi_env env, napi_value &member, FbType fieldType, uint8_t *buffer,
    uint32_t bufferLen, uint32_t &offset, napi_value parent)
{
    uint32_t vecHandle = ReadScalarValue<uint32_t>(buffer, offset);
    if (vecHandle == 0) {
        offset += sizeof(handle);
        return 0;
    }
    
    if (vecHandle > bufferLen - SIZEOF_MESSAGE_HEADER) {
        return -1;
    }
    uint32_t size = ReadScalarValue<uint32_t>(buffer, vecHandle);
    uint32_t vecDataOffset = vecHandle + sizeof(handle);
    int ret = DeserializeArrayMember(env, member, fieldType, size, buffer, bufferLen, vecDataOffset, parent);
    if (ret != 0) {
        return ret;
    }
    
    offset += sizeof(handle);
    return 0;
}

int32_t DeserializeArrayMember(napi_env env, napi_value &member, FbType fieldType, uint32_t length, uint8_t *buffer,
                               uint32_t bufferLen, uint32_t &offset, napi_value parent)
{
    napi_value array = nullptr;
    napi_status status = napi_create_array_with_length(env, length, &array);
    if (status != napi_ok) {
        return -1;
    }

    switch (fieldType) {
        case REPEATED_UINT8:
        case ARRAY_UINT8: {
            uint32_t size = length * sizeof(uint8_t);
            if (size > bufferLen || offset > bufferLen - size) {
                return -1;
            }
            for (uint32_t i = 0; i < length; ++i) {
                napi_value value = nullptr;
                uint8_t data = ReadScalarValue<uint8_t>(buffer, offset);
                status = napi_create_uint32(env, data, &value);
                if (status != napi_ok) {
                    return -1;
                }
                offset += sizeof(uint8_t);
                status = napi_set_element(env, array, i, value);
                if (status != napi_ok) {
                    return -1;
                }
            }
            break;
        }
        case REPEATED_UINT16:
        case ARRAY_UINT16: {
            uint32_t size = length * sizeof(uint16_t);
            if (size > bufferLen || offset > bufferLen - size) {
                return -1;
            }
            for (uint32_t i = 0; i < length; ++i) {
                napi_value value = nullptr;
                uint16_t data = ReadScalarValue<uint16_t>(buffer, offset);
                status = napi_create_uint32(env, data, &value);
                if (status != napi_ok) {
                    return -1;
                }
                offset += sizeof(uint16_t);
                status = napi_set_element(env, array, i, value);
                if (status != napi_ok) {
                    return -1;
                }
            }
            break;
        }
        case REPEATED_UINT32:
        case ARRAY_UINT32: {
            uint32_t size = length * sizeof(uint32_t);
            if (size > bufferLen || offset > bufferLen - size) {
                return -1;
            }
            for (uint32_t i = 0; i < length; ++i) {
                napi_value value = nullptr;
                uint32_t data = ReadScalarValue<uint32_t>(buffer, offset);
                status = napi_create_uint32(env, data, &value);
                if (status != napi_ok) {
                    return -1;
                }
                offset += sizeof(uint32_t);
                status = napi_set_element(env, array, i, value);
                if (status != napi_ok) {
                    return -1;
                }
            }
            break;
        }
        case REPEATED_UINT64:
        case ARRAY_UINT64: {
            uint32_t size = length * sizeof(uint64_t);
            if (size > bufferLen || offset > bufferLen - size) {
                return -1;
            }
            for (uint32_t i = 0; i < length; ++i) {
                napi_value value = nullptr;
                uint64_t data = ReadScalarValue<uint64_t>(buffer, offset);
                status = napi_create_bigint_uint64(env, data, &value);
                if (status != napi_ok) {
                    return -1;
                }
                offset += sizeof(uint64_t);
                status = napi_set_element(env, array, i, value);
                if (status != napi_ok) {
                    return -1;
                }
            }
            break;
        }
        case REPEATED_INT8:
        case ARRAY_INT8: {
            uint32_t size = length * sizeof(int8_t);
            if (size > bufferLen || offset > bufferLen - size) {
                return -1;
            }
            for (uint32_t i = 0; i < length; ++i) {
                napi_value value = nullptr;
                int8_t data = ReadScalarValue<int8_t>(buffer, offset);
                status = napi_create_int32(env, data, &value);
                if (status != napi_ok) {
                    return -1;
                }
                offset += sizeof(int8_t);
                status = napi_set_element(env, array, i, value);
                if (status != napi_ok) {
                    return -1;
                }
            }
            break;
        }
        case REPEATED_INT16:
        case ARRAY_INT16: {
            uint32_t size = length * sizeof(int16_t);
            if (size > bufferLen || offset > bufferLen - size) {
                return -1;
            }
            for (uint32_t i = 0; i < length; ++i) {
                napi_value value = nullptr;
                int16_t data = ReadScalarValue<int16_t>(buffer, offset);
                status = napi_create_int32(env, data, &value);
                if (status != napi_ok) {
                    return -1;
                }
                offset += sizeof(int16_t);
                status = napi_set_element(env, array, i, value);
                if (status != napi_ok) {
                    return -1;
                }
            }
            break;
        }
        case REPEATED_INT32:
        case ARRAY_INT32: {
            uint32_t size = length * sizeof(int32_t);
            if (size > bufferLen || offset > bufferLen - size) {
                return -1;
            }
            for (uint32_t i = 0; i < length; ++i) {
                napi_value value = nullptr;
                int32_t data = ReadScalarValue<int32_t>(buffer, offset);
                status = napi_create_int32(env, data, &value);
                if (status != napi_ok) {
                    return -1;
                }
                offset += sizeof(int32_t);
                status = napi_set_element(env, array, i, value);
                if (status != napi_ok) {
                    return -1;
                }
            }
            break;
        }
        case REPEATED_INT64:
        case ARRAY_INT64: {
            uint32_t size = length * sizeof(int64_t);
            if (size > bufferLen || offset > bufferLen - size) {
                return -1;
            }
            for (uint32_t i = 0; i < length; ++i) {
                napi_value value = nullptr;
                int64_t data = ReadScalarValue<int64_t>(buffer, offset);
                status = napi_create_bigint_int64(env, data, &value);
                if (status != napi_ok) {
                    return -1;
                }
                offset += sizeof(int64_t);
                status = napi_set_element(env, array, i, value);
                if (status != napi_ok) {
                    return -1;
                }
            }
            break;
        }
        case REPEATED_BOOL:
        case ARRAY_BOOL: {
            uint32_t size = length * sizeof(uint8_t);
            if (size > bufferLen || offset > bufferLen - size) {
                return -1;
            }
            for (uint32_t i = 0; i < length; ++i) {
                napi_value value = nullptr;
                uint8_t data = ReadScalarValue<uint8_t>(buffer, offset);
                status = napi_get_boolean(env, data, &value);
                if (status != napi_ok) {
                    return -1;
                }
                offset += sizeof(uint8_t);
                status = napi_set_element(env, array, i, value);
                if (status != napi_ok) {
                    return -1;
                }
            }
            break;
        }
        case REPEATED_FLOAT:
        case ARRAY_FLOAT: {
            uint32_t size = length * sizeof(float);
            if (size > bufferLen || offset > bufferLen - size) {
                return -1;
            }
            for (uint32_t i = 0; i < length; ++i) {
                napi_value value = nullptr;
                float data = ReadScalarValue<float>(buffer, offset);
                status = napi_create_double(env, data, &value);
                if (status != napi_ok) {
                    return -1;
                }
                offset += sizeof(float);
                status = napi_set_element(env, array, i, value);
                if (status != napi_ok) {
                    return -1;
                }
            }
            break;
        }
        case REPEATED_DOUBLE:
        case ARRAY_DOUBLE: {
            uint32_t size = length * sizeof(double);
            if (size > bufferLen || offset > bufferLen - size) {
                return -1;
            }
            for (uint32_t i = 0; i < length; ++i) {
                napi_value value = nullptr;
                double data = ReadScalarValue<double>(buffer, offset);
                status = napi_create_double(env, data, &value);
                if (status != napi_ok) {
                    return -1;
                }
                offset += sizeof(double);
                status = napi_set_element(env, array, i, value);
                if (status != napi_ok) {
                    return -1;
                }
            }
            break;
        }
        case REPEATED_STRING: {
            uint32_t size = length * sizeof(handle);
            if (size > bufferLen || offset > bufferLen - size) {
                return -1;
            }
            for (uint32_t i = 0; i < length; ++i) {
                napi_value value = nullptr;
                std::string data;
                if (ReadStringValue(buffer, bufferLen, offset, data) != 0) {
                    return -1;
                }
                status = napi_create_string_utf8(env, data.c_str(), data.length(), &value);
                if (status != napi_ok) {
                    return -1;
                }
                offset += sizeof(handle);
                status = napi_set_element(env, array, i, value);
                if (status != napi_ok) {
                    return -1;
                }
            }
            break;
        }
        case REPEATED_BYTES: {
            uint32_t size = length * sizeof(handle);
            if (size > bufferLen || offset > bufferLen - size) {
                return -1;
            }
            for (uint32_t i = 0; i < length; ++i) {
                napi_value value = nullptr;
                std::string data;
                if (ReadBytesValue(buffer, bufferLen, offset, data) != 0) {
                    return -1;
                }
                status = napi_create_string_utf8(env, data.c_str(), data.length(), &value);
                if (status != napi_ok) {
                    return -1;
                }
                offset += sizeof(handle);
                status = napi_set_element(env, array, i, value);
                if (status != napi_ok) {
                    return -1;
                }
            }
            break;
        }
        case REPEATED_MESSAGE: {
            uint32_t size = length * sizeof(handle);
            if (size > bufferLen || offset > bufferLen - size) {
                return -1;
            }

            std::string funcName = GetCreateFunctionName(env, member);
            if (funcName.empty()) {
                return -1;
            }
            for (uint32_t i = 0; i < length; ++i) {
                uint32_t msgHandle = ReadScalarValue<uint32_t>(buffer, offset);
                if (msgHandle == 0) {
                    offset += sizeof(handle);
                    continue;
                }
                napi_value newObj = CreateArktsObject(env, parent, funcName);
                if (newObj == nullptr) {
                    return -1;
                }
                int ret = DeserializeObject(env, newObj, buffer, bufferLen, msgHandle);
                if (ret != 0) {
                    return ret;
                }
                offset += sizeof(handle);
                status = napi_set_element(env, array, i, newObj);
                if (status != napi_ok) {
                    return -1;
                }
            }
            break;
        }
        default:
            return -1;
    }
    status = napi_set_named_property(env, member, VALUE_STR.c_str(), array);
    if (status != napi_ok) {
        return -1;
    }

    return 0;
}

napi_value CreateArktsObject(napi_env env, napi_value parent, const std::string &createFuncName)
{
    napi_status status;
    napi_value createFun;
    status = napi_get_named_property(env, parent, createFuncName.c_str(), &createFun);
    if (status != napi_ok) {
        return nullptr;
    }
    
    napi_value result;
    status = napi_call_function(env, nullptr, createFun, 0, nullptr, &result);
    if (status != napi_ok) {
        return nullptr;
    }

    napi_valuetype valueType{};
    status = napi_typeof(env, result, &valueType);
    if (status != napi_ok || valueType != napi_object) {
        return nullptr;
    }

    return result;
}

FbType GetFieldType(napi_env env, napi_value member)
{
    napi_status status{};
    napi_valuetype valueType{};
    status = napi_typeof(env, member, &valueType);
    if (status != napi_ok || valueType != napi_object) {
        return FB_TYPE_INVALID;
    }

    napi_value memberType;
    status = napi_get_named_property(env, member, TYPE_STR.c_str(), &memberType);
    if (status != napi_ok) {
        return FB_TYPE_INVALID;
    }

    size_t strSize;
    status = napi_get_value_string_utf8(env, memberType, NULL, 0, &strSize);
    if (status != napi_ok) {
        return FB_TYPE_INVALID;
    }

    std::string str(strSize + 1, 0);
    status = napi_get_value_string_utf8(env, memberType, const_cast<char *>(str.c_str()), strSize + 1, &strSize);
    if (status != napi_ok) {
        return FB_TYPE_INVALID;
    }

    auto iter = gTypeMap.find(str.c_str());
    if (iter == gTypeMap.end()) {
        return FB_TYPE_INVALID;
    }

    return static_cast<FbType>(iter->second);
}

std::string GetCreateFunctionName(napi_env env, napi_value member)
{
    napi_status status{};
    napi_valuetype valueType{};
    status = napi_typeof(env, member, &valueType);
    if (status != napi_ok || valueType != napi_object) {
        return "";
    }

    napi_value createFunName;
    status = napi_get_named_property(env, member, CREATE_STR.c_str(), &createFunName);
    if (status != napi_ok) {
        return "";
    }

    size_t strSize;
    status = napi_get_value_string_utf8(env, createFunName, NULL, 0, &strSize);
    if (status != napi_ok) {
        return "";
    }

    std::string nameStr(strSize + 1, 0);
    status = napi_get_value_string_utf8(env, createFunName, const_cast<char *>(nameStr.c_str()), strSize + 1, &strSize);
    if (status != napi_ok) {
        return "";
    }

    return nameStr.c_str();
}

int32_t ReadStringValue(uint8_t *buffer, uint32_t bufferLen, uint32_t offset, std::string &value)
{
    uint32_t strHandle = ReadScalarValue<uint32_t>(buffer, offset);
    if (strHandle == 0) {
        value = "";
        return 0;
    }
    if (strHandle > bufferLen - sizeof(handle)) {
        return -1;
    }
    uint32_t len = ReadScalarValue<uint32_t>(buffer, strHandle);
    if (len == 0 || len > bufferLen - sizeof(handle) - strHandle) {
        return -1;
    }
    char *data = static_cast<char *>(static_cast<void *>(buffer));
    value = std::string(data + strHandle + SIZEOF_HANDLE, len - 1);
    return 0;
}

int32_t ReadBytesValue(uint8_t *buffer, uint32_t bufferLen, uint32_t offset, std::string &value)
{
    uint32_t bytesHandle = ReadScalarValue<uint32_t>(buffer, offset);
    if (bytesHandle == 0) {
        value = "";
        return 0;
    }
    if (bytesHandle > bufferLen - sizeof(handle)) {
        return -1;
    }
    uint32_t len = ReadScalarValue<uint32_t>(buffer, bytesHandle);
    if (len > bufferLen - sizeof(handle) - bytesHandle) {
        return -1;
    }
    char *data = static_cast<char *>(static_cast<void *>(buffer));
    value = std::string(data + bytesHandle + SIZEOF_HANDLE, len);
    return 0;
}

} // namespace OHOS::NetStackExt::Flowbuf
