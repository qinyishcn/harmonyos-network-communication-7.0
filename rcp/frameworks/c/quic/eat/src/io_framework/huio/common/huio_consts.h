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

#ifndef UIO_UNIFORM_CONSTS
#define UIO_UNIFORM_CONSTS

#include <errno.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CODE_SUCCESS 0
#define CODE_INTERNAL_ERROR (-1)
#define CODE_SEND_PENDING (-2)
#define CODE_READ_FILE_ERROR (-3)
#define CODE_SEND_PENDING_EXCEED_MAX (-4)
#define CODE_WORKS_ERROR (-5)
#define CODE_RESOURCE_UNAVAILABLE (-6)
#define CODE_OUT_OF_MEMORY (-ENOMEM)
#define CODE_PARAM_ERROR (-EINVAL)

#define INVALID_FD (-1)

#define MAX_UDP_PAYLOAD_LEN 1472
#define MIN_MTU_LENGTH_EPOLL 1280
#define HUIO_IPV4_HEADER_LEN 20
#define HUIO_UDP_HEADER_LEN 8
#define HUIO_DEFAULT_MAX_MTU 1500

#ifdef __cplusplus
}
#endif

#endif