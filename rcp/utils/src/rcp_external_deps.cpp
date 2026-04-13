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

#include <rcp_native_log.h>

#include "rcp_external_deps.h"
#include "iservice_registry.h"
#include "system_ability_definition.h"
#include "bundle_mgr_interface.h"
#include "ipc_skeleton.h"

namespace OHOS::NetStackExt::ExtDeps {
bool RcpExternalDeps::IsDebugModeForSelf()
{
    const sptr<ISystemAbilityManager> systemAbilityManager =
        SystemAbilityManagerClient::GetInstance().GetSystemAbilityManager();
    // LCOV_EXCL_START
    if (systemAbilityManager == nullptr) {
        RCP_LOGE("IsDebugModeForSelf failed to get system ability mgr.");
        return false;
    }
    const sptr<IRemoteObject> remoteObject = systemAbilityManager->GetSystemAbility(BUNDLE_MGR_SERVICE_SYS_ABILITY_ID);
    if (remoteObject == nullptr) {
        RCP_LOGE("IsDebugModeForSelf failed to get bundle manager proxy.");
        return false;
    }
    const sptr<AppExecFwk::IBundleMgr> bundleMgrProxy = iface_cast<AppExecFwk::IBundleMgr>(remoteObject);
    if (bundleMgrProxy == nullptr) {
        RCP_LOGE("IsDebugModeForSelf failed to iface_cast bundle manager proxy.");
        return false;
    }
    AppExecFwk::BundleInfo bundleInfo;
    constexpr auto flag = static_cast<uint32_t>(AppExecFwk::GetBundleInfoFlag::GET_BUNDLE_INFO_WITH_APPLICATION);
    const auto res = bundleMgrProxy->GetBundleInfoForSelf(flag, bundleInfo);
    if (res != ERR_OK) {
        RCP_LOGE("IsDebugModeForSelf GetBundleInfoForSelf fail errCode = %{public}d.", res);
        return false;
    }
    return bundleInfo.applicationInfo.appProvisionType == AppExecFwk::Constants::APP_PROVISION_TYPE_DEBUG;
    // LCOV_EXCL_STOP
}

bool IsDebugModeForSelf()
{
    return RcpExternalDeps::IsDebugModeForSelf();
}
} // namespace OHOS::NetStackExt::ExtDeps