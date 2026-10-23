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

#ifndef NAPI_FLOWBUF_H
#define NAPI_FLOWBUF_H

#include <string>
#include "napi/native_api.h"

namespace OHOS::NetStackExt::Flowbuf {

constexpr uint32_t SIZEOF_BOOL = 1;
constexpr uint32_t SIZEOF_UINT8 = 1;
constexpr uint32_t SIZEOF_INT8 = 1;
constexpr uint32_t SIZEOF_UINT16 = 2;
constexpr uint32_t SIZEOF_INT16 = 2;
constexpr uint32_t SIZEOF_UINT32 = 4;
constexpr uint32_t SIZEOF_INT32 = 4;
constexpr uint32_t SIZEOF_UINT64 = 8;
constexpr uint32_t SIZEOF_INT64 = 8;
constexpr uint32_t SIZEOF_FLOAT = 4;
constexpr uint32_t SIZEOF_DOUBLE = 8;
constexpr uint32_t SIZEOF_OBJECT = 4;
constexpr uint32_t SIZEOF_HANDLE = 4;
constexpr uint32_t SIZEOF_MESSAGE_HEADER = 8;

constexpr uint32_t FB_HEADER_SIZE = 8;
constexpr uint32_t ROOT_START = 4;
using handle = uint32_t;

enum FbType {
    FB_TYPE_INVALID = -1,
    UINT8,
    UINT16,
    UINT32,
    UINT64,
    INT8,
    INT16,
    INT32,
    INT64,
    BOOL,
    FLOAT,
    DOUBLE,
    STRING,
    BYTES,
    MESSAGE,
    REPEATED_UINT8,
    REPEATED_UINT16,
    REPEATED_UINT32,
    REPEATED_UINT64,
    REPEATED_INT8,
    REPEATED_INT16,
    REPEATED_INT32,
    REPEATED_INT64,
    REPEATED_BOOL,
    REPEATED_FLOAT,
    REPEATED_DOUBLE,
    REPEATED_STRING,
    REPEATED_BYTES,
    REPEATED_MESSAGE,
    ARRAY_UINT8,
    ARRAY_UINT16,
    ARRAY_UINT32,
    ARRAY_UINT64,
    ARRAY_INT8,
    ARRAY_INT16,
    ARRAY_INT32,
    ARRAY_INT64,
    ARRAY_BOOL,
    ARRAY_FLOAT,
    ARRAY_DOUBLE,
    FB_TYPE_MAX,
};

int32_t Serialize(napi_env env, napi_value object, uint8_t *&buffer, uint32_t &length);
int32_t Deserialize(napi_env env, napi_value obj, const uint8_t *buffer, uint32_t bufferLen);

int32_t GetObjectBufferSize(napi_env env, napi_value object, uint32_t &totalSize);
int32_t GetFieldObjectSize(napi_env env, napi_value member, uint32_t &totalSize);
void GetStringBufferSize(napi_env env, napi_value object, uint32_t &totalSize);
void GetBytesBufferSize(napi_env env, napi_value object, uint32_t &totalSize);
uint32_t GetFieldSize(napi_env env, napi_value member);
void WriteHeader(uint8_t *buffer, uint32_t totalSize, uint32_t rootHandle);
int32_t WriteObjectToBuffer(napi_env env, napi_value object, uint8_t *buffer, uint32_t &offset);
int32_t WriteData(napi_env env, napi_value member, uint8_t *buffer, uint32_t &offset, uint32_t &dataOffset);

// helper
napi_value GetArrayElement(napi_env env, napi_value array, uint32_t index);
uint32_t GetArraySize(napi_env env, napi_value array);
uint32_t GetRepeatedSize(napi_env env, napi_value repeated);

// write field
template <typename T>
void WriteScalar(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &offset)
{
    double value;
    napi_get_value_double(env, memberValue, &value);
    *static_cast<T *>(static_cast<void *>(buffer + offset)) = static_cast<T>(value);
    offset += sizeof(T);
}

template <typename T>
void WriteArrScalar(napi_env env, napi_value member, uint8_t *buffer, uint32_t &offset)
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
        WriteScalar<T>(env, element, buffer, offset);
    }
    offset += (capacity - length) * sizeof(T);
}

template <typename T>
uint32_t WriteRepeatedScalar(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset)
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
        WriteScalar<T>(env, element, buffer, dataOffset);
    }
    return head;
}

void WriteHandleOffset(uint8_t *buffer, uint32_t &offset, uint32_t handle);
void WriteBool(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &offset);
void WriteArrBool(napi_env env, napi_value member, uint8_t *buffer, uint32_t &offset);
uint32_t WriteRepeatedBool(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset);
int32_t WriteInt64(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &offset);
int32_t WriteArrInt64(napi_env env, napi_value member, uint8_t *buffer, uint32_t &offset);
uint32_t WriteRepeatedInt64(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset);
int32_t WriteUint64(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &offset);
int32_t WriteArrUint64(napi_env env, napi_value member, uint8_t *buffer, uint32_t &offset);
uint32_t WriteRepeatedUint64(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset);

typedef int32_t (*WriteBigInt)(napi_env env, napi_value element, uint8_t *buffer, uint32_t &offset);
int32_t WriteArrBigInt(napi_env env, napi_value member, uint8_t *buffer, uint32_t &offset, WriteBigInt writeBigInt);
uint32_t WriteRepeatedBigInt(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset,
    WriteBigInt writeBigInt);
uint32_t WriteString(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset);
uint32_t WriteRepeatedString(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset);
uint32_t WriteBytes(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset);
uint32_t WriteRepeatedBytes(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset);
int64_t WriteObject(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset);
int64_t WriteRepeatedObject(napi_env env, napi_value memberValue, uint8_t *buffer, uint32_t &dataOffset);

// deserialize related code
int32_t Deserialize(napi_env env, napi_value obj, const uint8_t *buffer, uint32_t bufferLen);
int32_t DeserializeObject(napi_env env, napi_value obj, uint8_t *buffer, uint32_t bufferLen, uint32_t offset);
int32_t DeserializeSingleMember(napi_env env, napi_value &member, FbType field_type, uint8_t *buffer,
                                uint32_t bufferLen, uint32_t &offset, napi_value parent);
int32_t DeserializeRepeatedMember(napi_env env, napi_value &member, FbType field_type, uint8_t *buffer,
                                  uint32_t bufferLen, uint32_t &offset, napi_value parent);
int32_t DeserializeArrayMember(napi_env env, napi_value &member, FbType field_type, uint32_t length, uint8_t *buffer,
                               uint32_t bufferLen, uint32_t &offset, napi_value parent);
FbType GetFieldType(napi_env env, napi_value member);
int32_t ReadStringValue(uint8_t *buffer, uint32_t bufferLen, uint32_t offset, std::string &value);
int32_t ReadBytesValue(uint8_t *buffer, uint32_t bufferLen, uint32_t offset, std::string &value);
napi_value CreateArktsObject(napi_env env, napi_value parent, const std::string &createFuncName);
std::string GetCreateFunctionName(napi_env env, napi_value member);

template <class T> T ReadScalarValue(uint8_t *buffer, uint32_t offset)
{
    return *static_cast<T *>(static_cast<void *>(&buffer[offset]));
};

} // namespace OHOS::NetStackExt::Flowbuf

#endif // NAPI_FLOWBUF_H
