/*
 * Copyright (c) Huawei Technologies Co., Ltd. 2024-2025. All rights reserved.
 */

#include "session_context.h"

namespace OHOS::NetStackExt::Rcp {
void SessionContext::Delete()
{
    NapiUtils::DeleteReference(env, sessionRef);
}
} // namespace OHOS::NetStackExt::Rcp