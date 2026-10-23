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

#ifndef DCP_RPC_COMPRESS_H
#define DCP_RPC_COMPRESS_H

#include <stdint.h>

#define COMPRESS_THRESHOLD 10000

typedef enum {
    ORIGINAL,
    COMPRESS
} CompressPolicy;

CompressPolicy GetCompressPolicy(uint32_t size);
int32_t AdaptiveCompress(const char *src, char *dst, uint32_t srcSize);
uint32_t AdaptiveCompressBound(uint32_t inputSize);
int32_t AdaptiveDecompress(const char *src, char *dst, uint32_t srcSize, uint32_t dstCapacity);
#endif
