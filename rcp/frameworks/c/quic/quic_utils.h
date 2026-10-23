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

#ifndef REMOTE_COMMUNICATION_QUIC_UTILS_H
#define REMOTE_COMMUNICATION_QUIC_UTILS_H

#include <string>
#include "rcp_quic.h"
#include "eat.h"
#include "eat_worker.h"

inline constexpr uint32_t DEFAULT_MTU = 1280;
inline const char *const WORKER_CORE_MASK = "0x2";

Rcp_QuicErrorCode ConvertEatErrorToQuicError(EAT_ErrorCode eatError);
std::string EatAddrToString(const EAT_Addr *addr);
std::string BytesToHex(const uint8_t *data, size_t len);
void FreeQuicSlistInternal(Rcp_QuicSlist *list);

class QuicConnectionWorker {
public:
    static QuicConnectionWorker &GetInstance();
    QuicConnectionWorker();
    ~QuicConnectionWorker();
    EAT_Worker *GetWorker();
    EAT_IoOps *GetIoOps();

private:
    EAT_WorkerPool *workerPool;
    EAT_IoOps *ioOps;
};

bool HasInternetPermission();
#endif // REMOTE_COMMUNICATION_QUIC_UTILS_H
