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

#include "timer.h"

#include <stdlib.h>

static inline EAT_TimerAlarm *EAT_AlarmCast(HlistNode *node)
{
    // |node| is the first field of EAT_TimerAlarm
    return (EAT_TimerAlarm *)((void *)(node));
}

bool EAT_TimerInitialize(EAT_Timer *timer, uint64_t now)
{
    if (timer == NULL) {
        return false;
    }

    timer->currentTime = now & (~EAT_TIMER_ACCURACY_MASK);
    timer->nextExpirationTime = UINT64_MAX;
    timer->alarmCnt = 0U;
    HLIST_INIT(&timer->farawaySlot);

    for (uint32_t i = 0; i < EAT_TIMER_WHEEL_CNT; ++i) {
        EAT_TimerWheel *wheel = &timer->wheels[i];
        wheel->curTick = 0;
        wheel->alarmCnt = 0;
        for (uint32_t j = 0; j < EAT_TIMER_SLOT_CNT; ++j) {
            HLIST_INIT(&wheel->slot[j]);
        }
    }

    return true;
}

void EAT_TimerFinalize(EAT_Timer *timer)
{
    if (timer == NULL) {
        return;
    }

    timer->alarmCnt = 0U;
    timer->nextExpirationTime = UINT64_MAX;
    HlistNode *cur = HLIST_FIRST(&timer->farawaySlot);
    while (cur != NULL) {
        EAT_TimerAlarm *curAlarm = EAT_AlarmCast(cur);
        cur = cur->next;
        free(curAlarm);
    }
    HLIST_INIT(&timer->farawaySlot);

    for (uint32_t i = 0; i < EAT_TIMER_WHEEL_CNT; ++i) {
        EAT_TimerWheel *wheel = &timer->wheels[i];
        wheel->curTick = 0;
        wheel->alarmCnt = 0;
        for (uint32_t j = 0; j < EAT_TIMER_SLOT_CNT; ++j) {
            cur = HLIST_FIRST(&wheel->slot[j]);
            while (cur != NULL) {
                EAT_TimerAlarm *curAlarm = EAT_AlarmCast(cur);
                cur = cur->next;
                free(curAlarm);
            }
            HLIST_INIT(&wheel->slot[j]);
        }
    }
}

static void EAT_TimerAddAlarmToSlot(Hlist *slot, EAT_TimerAlarm *alarm)
{
    HlistNode *pre = NULL;
    HlistNode *cur = HLIST_FIRST(slot);
    while (cur != NULL) {
        EAT_TimerAlarm *curAlarm = EAT_AlarmCast(cur);
        if (curAlarm->expirationTime > alarm->expirationTime) {
            break;
        }
        pre = cur;
        cur = cur->next;
    }

    if (cur == NULL) {
        HlistAddTail(slot, &alarm->node);
    } else if (pre == NULL) {
        HlistAddHead(slot, &alarm->node);
    } else {
        HlistAddAfter(slot, pre, &alarm->node);
    }
}

static void EAT_TimerAddAlarmToWheel(EAT_Timer *timer, EAT_TimerAlarm *alarm)
{
    uint64_t ticks = (alarm->expirationTime - timer->currentTime) >> EAT_TIMER_ACCURACY_BITS;
    uint32_t i = 0;
    for (; i < EAT_TIMER_WHEEL_CNT; ++i) {
        uint64_t next = ticks >> EAT_TIMER_SLOT_CNT_BITS;
        if (next == 0U) {
            break;
        }
        ticks = next;
    }

    EAT_TimerWheel *wheel = &timer->wheels[i];
    ++wheel->alarmCnt;
    uint32_t slotIndex = (wheel->curTick + ticks) & EAT_TIMER_SLOT_CNT_MASK;
    alarm->wheel = i;
    EAT_TimerAddAlarmToSlot(&wheel->slot[slotIndex], alarm);
}

EAT_TimerAlarm *EAT_TimerSetAlarm(
    EAT_Timer *timer, uint64_t expirationTime, void *arg, void (*expireCb)(void *arg, uint64_t now))
{
    if ((timer == NULL) || (expireCb == NULL)) {
        return NULL;
    }

    EAT_TimerAlarm *alarm = (EAT_TimerAlarm *)malloc(sizeof(EAT_TimerAlarm));
    if (alarm == NULL) {
        return NULL;
    }

    if (expirationTime < timer->currentTime) {
        alarm->expirationTime = timer->currentTime;
    } else {
        alarm->expirationTime = expirationTime;
    }
    alarm->arg = arg;
    alarm->onAlarmCb = expireCb;
    if ((alarm->expirationTime - timer->currentTime) >= EAT_TIMER_MAX_EXPIRATION_TIME) {
        alarm->wheel = EAT_TIMER_WHEEL_CNT;
        EAT_TimerAddAlarmToSlot(&timer->farawaySlot, alarm);
    } else {
        EAT_TimerAddAlarmToWheel(timer, alarm);
    }

    if (alarm->expirationTime < timer->nextExpirationTime) {
        timer->nextExpirationTime = alarm->expirationTime;
    }
    ++timer->alarmCnt;
    return alarm;
}

static void EAT_TimerUpdateNextExpirationTime(EAT_Timer *timer)
{
    if (timer->alarmCnt == 0) {
        timer->nextExpirationTime = UINT64_MAX;
        return;
    }

    for (uint32_t i = 0; i < EAT_TIMER_WHEEL_CNT; ++i) {
        EAT_TimerWheel *wheel = &timer->wheels[i];
        if (wheel->alarmCnt == 0) {
            continue;
        }

        uint32_t tick = wheel->curTick;
        for (uint32_t j = 0; j < EAT_TIMER_SLOT_CNT; ++j) {
            HlistNode *cur = HLIST_FIRST(&wheel->slot[tick]);
            if (cur != NULL) {
                timer->nextExpirationTime = EAT_AlarmCast(cur)->expirationTime;
                return;
            }
            tick = (tick + 1) & EAT_TIMER_SLOT_CNT_MASK;
        }
    }

    timer->nextExpirationTime = EAT_AlarmCast(HLIST_FIRST(&timer->farawaySlot))->expirationTime;
}

void EAT_TimerCancelAlarm(EAT_Timer *timer, EAT_TimerAlarm *alarm)
{
    if ((timer == NULL) || (alarm == NULL)) {
        return;
    }

    // alarm is already removed or is in expiredTimes list (EAT_TimerCancelAlarm called in ExpirationCb)
    if (!HLIST_NODE_LINKED(&alarm->node) || (alarm->node.list == &timer->expiredTimes)) {
        return;
    }

    if (alarm->wheel < EAT_TIMER_WHEEL_CNT) {
        --timer->wheels[alarm->wheel].alarmCnt;
    }
    --timer->alarmCnt;
    HlistDelNode(&alarm->node);
    if (timer->nextExpirationTime >= alarm->expirationTime) {
        EAT_TimerUpdateNextExpirationTime(timer);
    }
    free(alarm);
}

uint64_t EAT_TimerGetNextExpirationTime(EAT_Timer *timer)
{
    if (timer == NULL) {
        return UINT64_MAX;
    }
    return timer->nextExpirationTime;
}

static void EAT_TimerRunExpirationCb(Hlist *expiredTimes, uint64_t now)
{
    HlistNode *cur = HLIST_FIRST(expiredTimes);
    while (cur != NULL) {
        EAT_TimerAlarm *curAlarm = EAT_AlarmCast(cur);
        cur = cur->next;
        curAlarm->onAlarmCb(curAlarm->arg, now);
        free(curAlarm);
    }
}

static void EAT_TimerProcessFarawaySlot(EAT_Timer *timer, uint64_t now, Hlist *expiredTimes)
{
    HlistNode *cur = HLIST_FIRST(&timer->farawaySlot);
    while (cur != NULL) {
        EAT_TimerAlarm *curAlarm = EAT_AlarmCast(cur);
        cur = cur->next;
        if (curAlarm->expirationTime <= now) {
            HlistDel(&timer->farawaySlot, &curAlarm->node);
            HlistAddTail(expiredTimes, &curAlarm->node);
            --timer->alarmCnt;
            continue;
        }

        if ((timer->nextExpirationTime == UINT64_MAX) && (timer->alarmCnt == timer->farawaySlot.size)) {
            timer->nextExpirationTime = curAlarm->expirationTime;
        }

        if ((curAlarm->expirationTime - timer->currentTime) >= EAT_TIMER_MAX_EXPIRATION_TIME) {
            break;
        }

        // move alarm to wheel
        HlistDel(&timer->farawaySlot, &curAlarm->node);
        EAT_TimerAddAlarmToWheel(timer, curAlarm);
    }
}

static uint32_t EAT_TimerUpdateWheel(
    EAT_Timer *timer, uint32_t wheelLevel, uint64_t now, uint64_t ticks, Hlist *expiredTimes)
{
    EAT_TimerWheel *wheel = &timer->wheels[wheelLevel];
    uint32_t wheelTicks = (uint32_t)(ticks & EAT_TIMER_SLOT_CNT_MASK);
    uint32_t carryUp = 0;
    uint32_t j = 0;

    for (; j < wheelTicks; ++j) {
        timer->alarmCnt -= wheel->slot[wheel->curTick].size;
        wheel->alarmCnt -= wheel->slot[wheel->curTick].size;
        HlistCat(expiredTimes, &wheel->slot[wheel->curTick]);
        ++wheel->curTick;
        if (wheel->curTick >= EAT_TIMER_SLOT_CNT) {
            wheel->curTick = 0;
            carryUp = 1;  // upper level wheel's tick should move forward by 1 step
        }
    }

    if ((ticks >> EAT_TIMER_SLOT_CNT_BITS) > 0LLU) {
        // upper level wheel has ticks to take, so all alarms in current wheel were expired.
        uint32_t curTick = wheel->curTick;
        for (; (j < EAT_TIMER_SLOT_CNT) && (wheel->alarmCnt > 0); ++j) {
            timer->alarmCnt -= wheel->slot[curTick].size;
            wheel->alarmCnt -= wheel->slot[curTick].size;
            HlistCat(expiredTimes, &wheel->slot[curTick]);
            curTick = (curTick + 1) & EAT_TIMER_SLOT_CNT_MASK;
        }
        return carryUp;
    }

    // find out the expired alarms in current tick slot, and update nextExpirationTime
    HlistNode *cur = HLIST_FIRST(&wheel->slot[wheel->curTick]);
    while (cur != NULL) {
        EAT_TimerAlarm *curAlarm = EAT_AlarmCast(cur);
        cur = cur->next;
        if (curAlarm->expirationTime <= now) {
            --timer->alarmCnt;
            --wheel->alarmCnt;
            HlistDelNode(&curAlarm->node);
            HlistAddTail(expiredTimes, &curAlarm->node);
            continue;
        }

        if (timer->nextExpirationTime == UINT64_MAX) {
            timer->nextExpirationTime = curAlarm->expirationTime;
        }

        if (wheelLevel == 0) {
            break;
        }

        // move to lower level wheel
        --wheel->alarmCnt;
        HlistDelNode(&curAlarm->node);
        EAT_TimerAddAlarmToWheel(timer, curAlarm);
    }

    return carryUp;
}

void EAT_TimerProcess(EAT_Timer *timer, uint64_t now)
{
    if ((timer == NULL) || (now < timer->currentTime)) {
        return;
    }

    HLIST_INIT(&timer->expiredTimes);
    uint64_t ticks = (now - timer->currentTime) >> EAT_TIMER_ACCURACY_BITS;
    timer->currentTime = now & (~EAT_TIMER_ACCURACY_MASK);
    if (timer->nextExpirationTime <= now) {
        // need to update nextExpirationTime
        timer->nextExpirationTime = UINT64_MAX;
    }

    for (uint32_t wheelLevel = 0; wheelLevel < EAT_TIMER_WHEEL_CNT; ++wheelLevel) {
        uint32_t carryUp = EAT_TimerUpdateWheel(timer, wheelLevel, now, ticks, &timer->expiredTimes);
        ticks >>= EAT_TIMER_SLOT_CNT_BITS;
        ticks += carryUp;
        if (ticks == 0LLU) {
            break;
        }
    }

    EAT_TimerProcessFarawaySlot(timer, now, &timer->expiredTimes);
    if (timer->nextExpirationTime == UINT64_MAX) {
        EAT_TimerUpdateNextExpirationTime(timer);
    }

    EAT_TimerRunExpirationCb(&timer->expiredTimes, now);
}