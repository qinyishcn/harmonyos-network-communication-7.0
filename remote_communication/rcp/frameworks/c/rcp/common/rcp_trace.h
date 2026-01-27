/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#ifndef RCP_TRACE_C_H
#define RCP_TRACE_C_H

#include "app_event.h"
#include "app_event_processor_mgr.h"
#include "rcp.h"
#include "rcp/response.h"

namespace OHOS::NetStackExt::Rcp {
#ifdef __cplusplus
extern "C" {
#endif

#define RCP_APINAME_FETCH "HMS_Rcp_Fetch"
#define RCP_SDK_NAME "RemoteCommunicationKit"

#define RCP_API_RESULT_SUCCESS 0
#define RCP_API_RESULT_FAILED 1

void RcpTraceApiEvent(int result, int errCode, int64_t startTime, const std::optional<ExtendResponseInfo> &info);

#ifdef __cplusplus
}
#endif
}

#endif