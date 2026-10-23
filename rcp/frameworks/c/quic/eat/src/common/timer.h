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

#ifndef EAT_TIMER_H
#define EAT_TIMER_H

#include <stdint.h>
#include <stdbool.h>

#include "hlist.h"

#ifdef __cplusplus
extern "C" {
#endif

#define EAT_TIMER_WHEEL_CNT 4U

#define EAT_TIMER_SLOT_CNT_BITS 6U                          // 64 slots
#define EAT_TIMER_SLOT_CNT (1U << EAT_TIMER_SLOT_CNT_BITS)  // 2^EAT_TIMER_SLOT_CNT_BITS slot count per wheel
#define EAT_TIMER_SLOT_CNT_MASK (EAT_TIMER_SLOT_CNT - 1)

#define EAT_TIMER_ACCURACY_BITS 8U                            // 256 us
#define EAT_TIMER_ACCURACY (1LLU << EAT_TIMER_ACCURACY_BITS)  // 2^EAT_TIMER_ACCURACY_BITS us per slot
#define EAT_TIMER_ACCURACY_MASK (EAT_TIMER_ACCURACY - 1)

#define EAT_TIMER_MAX_EXPIRATION_TIME \
    (1LLU << (EAT_TIMER_ACCURACY_BITS + EAT_TIMER_SLOT_CNT_BITS * EAT_TIMER_WHEEL_CNT))

typedef struct EAT_TimerWheel {
    uint32_t curTick;
    uint32_t alarmCnt;
    Hlist slot[EAT_TIMER_SLOT_CNT];
} EAT_TimerWheel;

typedef struct EAT_Timer {
    uint64_t currentTime;
    // The expiration time (in us) for the next alarms in the timer.
    uint64_t nextExpirationTime;
    uint64_t alarmCnt;
    Hlist farawaySlot;  // alarms whose expiration time are faraway
    EAT_TimerWheel wheels[EAT_TIMER_WHEEL_CNT];
    Hlist expiredTimes;
} EAT_Timer;

typedef struct EAT_TimerAlarm {
    HlistNode node;  // node should be the first field of EAT_TimerAlarm
    uint32_t wheel;
    uint64_t expirationTime;  // us
    void *arg;
    void (*onAlarmCb)(void *arg, uint64_t now);
} EAT_TimerAlarm;

// Initialize the |timer| and set the time to |now|.
bool EAT_TimerInitialize(EAT_Timer *timer, uint64_t now);
// Finalize a |timer|, remove all alarms if any.
void EAT_TimerFinalize(EAT_Timer *timer);
// Create a new alarm which will be fired at |expirationTime (us)|, and |expireCb| will be called with parameter |arg|.
EAT_TimerAlarm *EAT_TimerSetAlarm(
    EAT_Timer *timer, uint64_t expirationTime, void *arg, void (*expireCb)(void *arg, uint64_t now));
// Cancel an alarm
void EAT_TimerCancelAlarm(EAT_Timer *timer, EAT_TimerAlarm *alarm);
// Get the expiration time of the near alarm, UINT64_MAX will be returned when there is no alarm on the timer.
uint64_t EAT_TimerGetNextExpirationTime(EAT_Timer *timer);
// Update the timer status by current time |now| and execute the expired alarms.
void EAT_TimerProcess(EAT_Timer *timer, uint64_t now);

#ifdef __cplusplus
}
#endif
#endif  // EAT_TIMER_H
