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

#ifndef EAT_CONNECTION_NOTIFIER_H
#define EAT_CONNECTION_NOTIFIER_H

#include "frame.h"

#ifdef __cplusplus
extern "C" {
#endif

struct EAT_Connection;

typedef struct EAT_ConnectionNotifier {
    struct EAT_Connection *handler;

    // Used to notify connection when a packet containing a frame is acked or lost.
    void (*onFrameAcked)(struct EAT_Connection *handler, const EAT_Frame *frame);
    bool (*onFrameRetransmit)(struct EAT_Connection *handler, const EAT_Frame *frame, EAT_RetransmissionType type);
} EAT_ConnectionNotifier;

#ifdef __cplusplus
}
#endif
#endif
