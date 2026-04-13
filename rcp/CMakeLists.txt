# Copyright (c) 2026 Huawei Device Co., Ltd.
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

file(GLOB_RECURSE RCP_NATIVE_SOURCE "frameworks/native/**/*.cpp")
file(GLOB_RECURSE RCP_JS_SOURCE "frameworks/js/napi/rcp/**/*.cpp")
file(GLOB_RECURSE RCP_UTILS_SOURCE "utils/src/*.cpp")

add_library(rcp_native SHARED
    ${RCP_NATIVE_SOURCE}
    ${RCP_UTILS_SOURCE}
)

include_directories(../../../../../../developtools/profiler/device/plugins/network_profiler/client/include)
include_directories(../../../../../../developtools/profiler/device/services/shared_memory/include)
include_directories(../../../../../../developtools/profiler/device/plugins/api/include)
include_directories(../../../../../../developtools/profiler/device/base/include)
include_directories(../../../../../../developtools/profiler/device/services/ipc/include)
include_directories(../../../../../../base/time/time_service/interfaces/inner_api/include)
include_directories(../../../../../../foundation/bundlemanager/bundle_framework/interfaces/inner_api/appexecfwk_core/include)
include_directories(../../../../../../foundation/bundlemanager/bundle_framework/interfaces/inner_api/appexecfwk_core/include/bundlemgr)
include_directories(../../../../../../foundation/bundlemanager/bundle_framework/interfaces/inner_api/appexecfwk_base/include)

target_link_directories(rcp_native PUBLIC ../c_utils/build)
target_link_directories(rcp_native PUBLIC ../jsoncpp/build/lib)
target_link_directories(rcp_native PUBLIC ../securec)
target_link_directories(rcp_native PUBLIC ../curl/build/lib)
target_link_libraries(rcp_native securec)
target_link_libraries(rcp_native curl)
target_link_libraries(rcp_native uv)
target_include_directories(rcp_native PUBLIC
    interfaces/innerkits/include
    frameworks/native/rcp/include
    frameworks/native/urpc/include
    frameworks/native/synchronization/include
    utils/include
    ../../../../../../../base/hiviewdfx/hitrace/interfaces/native/innerkits/include/hitrace_meter
    )

add_library(rcp_napi SHARED
    ${RCP_JS_SOURCE}
    utils/src/napi_utils.cpp
    )
target_include_directories(rcp_napi PUBLIC
    interfaces/innerkits/include
    frameworks/native/rcp/include
    frameworks/js/napi/rcp/include
    utils/include
    )

add_subdirectory(frameworks/c/rcp)