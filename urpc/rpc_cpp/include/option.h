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

#ifndef URPC_OPTION
#define URPC_OPTION
#include "urpc.h"
 
namespace UrpcInternal {
class MessageOptionInner {
public:
    void SetResumeSwitch(bool resumeSwitch);
    bool GetResumeSwitch();
    void SetPrority(uint32_t priority);
    uint32_t GetPriority() const;

private:
    bool m_resumeSwitch = false;
    uint32_t m_priority = 0;
};
} // namespace UrpcInternal
#endif // ifndef URPC_OPTION