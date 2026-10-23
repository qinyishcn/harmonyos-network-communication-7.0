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

#include "option.h"
#include "nstackx_log.h"
#include "nstackx_error.h"
#include "urpc.h"

namespace UrpcInternal {

static constexpr uint32_t URPC_MAX_PRIORITY = 3;

void MessageOptionInner::SetResumeSwitch(bool resumeSwitch)
{
    m_resumeSwitch = resumeSwitch;
}

bool MessageOptionInner::GetResumeSwitch()
{
    return m_resumeSwitch;
}

void MessageOptionInner::SetPrority(uint32_t priority)
{
    if (priority > URPC_MAX_PRIORITY) {
        m_priority = URPC_MAX_PRIORITY;
    } else {
        m_priority = priority;
    }
}

uint32_t MessageOptionInner::GetPriority() const
{
    return m_priority;
}
}

namespace Urpc {
using UrpcInternal::MessageOptionInner;

void StubOption::set_timeout(uint32_t timeOut)
{
    m_timeOut = timeOut;
}

uint32_t StubOption::GetTimeOut()
{
    return m_timeOut;
}

MessageOption::MessageOption()
{
    m_inner = std::make_shared<MessageOptionInner>();
}
 
MessageOption::~MessageOption() {}
 
MessageOption::MessageOption(const MessageOption &other)
{
    m_inner = std::make_shared<MessageOptionInner>();
    *m_inner = *(other.m_inner);
}
 
MessageOption &MessageOption::operator=(const MessageOption &other)
{
    *(this->m_inner) = *(other.m_inner);
    return *this;
}

void MessageOption::SetResumeSwitch(bool resumeSwitch)
{
    m_inner->SetResumeSwitch(resumeSwitch);
}
 
bool MessageOption::GetResumeSwitch() const
{
    return m_inner->GetResumeSwitch();
}

void MessageOption::SetPrority(uint32_t priority)
{
    m_inner->SetPrority(priority);
}

uint32_t MessageOption::GetPriority() const
{
    return m_inner->GetPriority();
}
}