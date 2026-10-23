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

#include "dcp_rpc_compress.h"

#include "securec.h"
#include "nstackx_log.h"
#include "nstackx_error.h"
#include "dcp_rpc_time.h"

#ifndef NO_WITH_LZ4
#include "lz4.h"
#endif

#define TAG "NSTACKX_RPC_COMPRESS"

CompressPolicy GetCompressPolicy(uint32_t size)
{
#ifdef BUILD_WITH_UNITRANS
    (void)size;
    (void)COMPRESS_THRESHOLD;
    return ORIGINAL;
#else
    // a naive policy: compress message which > 10KB
    if (size > COMPRESS_THRESHOLD) {
        return COMPRESS;
    } else {
        return ORIGINAL;
    }
#endif
}

int32_t AdaptiveCompress(const char *src, char *dst, uint32_t srcSize)
{
#ifndef NO_WITH_LZ4
    if (srcSize > (uint32_t)INT_MAX) {
        return NSTACKX_EFAILED;
    }
    return LZ4_compress_default(src, dst, (int)srcSize, LZ4_compressBound((int)srcSize));
#else
    if (memcpy_s(dst, srcSize, src, srcSize) != 0) {
        return NSTACKX_EFAILED;
    }
    return (int32_t)srcSize;
#endif
}

uint32_t AdaptiveCompressBound(uint32_t inputSize)
{
#ifndef NO_WITH_LZ4
    if (inputSize > (uint32_t)INT_MAX) {
        return 0;
    }
    return (uint32_t)LZ4_compressBound((int)inputSize);
#else
    return inputSize;
#endif
}

int32_t AdaptiveDecompress(const char *src, char *dst, uint32_t srcSize, uint32_t dstCapacity)
{
#ifndef NO_WITH_LZ4
    return LZ4_decompress_safe(src, dst, (int)srcSize, (int)dstCapacity);
#else
    if (memcpy_s(dst, dstCapacity, src, srcSize) != 0) {
        return NSTACKX_EFAILED;
    }
    return (int32_t)dstCapacity;
#endif
}
