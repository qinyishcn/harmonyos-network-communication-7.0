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

#include "urpc.h"
#include "nstackx_log.h"
#include "nstackx_error.h"
#include "dcp_rpc_data.h"
#include "urpc_tool_func.h"
constexpr char TAG[]  = "NSTACKX_URPC_ASYNC_CLIENT_TAG";

namespace Urpc {
AsyncClientTag::AsyncClientTag(Stub *stub)
{
    m_stub = stub;
}

void AsyncClientTag::SetRequestId(int32_t requestId)
{
    m_requestId = requestId;
}

int32_t AsyncClientTag::GetRequestId()
{
    return m_requestId;
}

int32_t AsyncClientTag::Wait(StubReply &reply)
{
    if (m_stub == nullptr || m_requestId < 0) {
        LOGE(TAG, "invalid input");
        return URPC_RETURN_ERROR;
    }
    return m_stub->WaitReply(reply, m_requestId);
}
}