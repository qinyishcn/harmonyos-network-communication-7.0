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

#include "congestion_sender.h"
#include "bbr_sender.h"
#include "cubic_sender.h"
#include "log.h"

#define EAT_LOG_MODULE_ID_CURRENT EAT_LOG_MODULE_ID_CC

static const char *g_ccDesc[EAT_NUM_CONGESTION_CONTROL_TYPES] = {
    "CUBIC",
    "BBR",
    "NONE",
};

EAT_ErrorCode EAT_CongestionSenderInitialize(
    EAT_CongestionSender *congestionSender, const EAT_CongestionControlConfig *config)
{
    if (congestionSender == NULL || config->cc >= EAT_NUM_CONGESTION_CONTROL_TYPES) {
        return EAT_ERROR_CODE_INVALID_PARAM;
    }

    EAT_ErrorCode err = EAT_ERROR_CODE_FAILED;
    switch (config->cc) {
        case EAT_CONGESTION_CONTROL_CUBIC:
            congestionSender->ccAlgorithm = EAT_CONGESTION_CONTROL_CUBIC;
            err = EAT_CubicSenderCreate(congestionSender, config);
            break;
        case EAT_CONGESTION_CONTROL_BBR:
            congestionSender->ccAlgorithm = EAT_CONGESTION_CONTROL_BBR;
            err = EAT_BbrSenderCreate(congestionSender, config);
            break;
        case EAT_CONGESTION_CONTROL_NONE:
            congestionSender->ccAlgorithm = EAT_CONGESTION_CONTROL_NONE;
            err = EAT_ERROR_CODE_SUCCESS;
            break;
        case EAT_NUM_CONGESTION_CONTROL_TYPES:
            /* fall through */
        default:
            break;
    }

    if (err == EAT_ERROR_CODE_SUCCESS) {
        EAT_LOG_DTL("Use Congestion Control Algorithm : %s", g_ccDesc[config->cc]);
        return err;
    }
    EAT_LOG_ERR("failed to create cc sender with algorithm %s", g_ccDesc[config->cc]);
    return err;
}

void EAT_CongestionSenderFinalize(EAT_CongestionSender *congestionSender)
{
    if (congestionSender == NULL || congestionSender->ccCtx == NULL ||
        congestionSender->actions.destroyCongestionSender == NULL) {
        return;
    }

    congestionSender->actions.destroyCongestionSender(congestionSender->ccCtx);
}