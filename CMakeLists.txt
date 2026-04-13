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

cmake_minimum_required(VERSION 3.20)
project(remote_communication)

set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_EXPORT_COMPILE_COMMANDS True)

set(CMAKE_CXX_FLAGS "-O2 -fdata-sections -ffunction-sections -fno-omit-frame-pointer -g2 -ggnu-pubnames -fno-common -Wheader-hygiene -Wstring-conversion -Wtautological-overlap-compare -fPIE -ftrivial-auto-var-init=zero -enable-trivial-auto-var-init-zero-knowing-it-will-be-removed-from-clang -std=c++17 -fno-exceptions -fno-rtti -Wall -Werror -Wextra -Wimplicit-fallthrough -Wthread-safety -Wno-missing-field-initializers -Wno-unused-parameter -Wno-c++11-narrowing -Wno-unneeded-internal-declaration -Wno-error=c99-designator -Wno-error=anon-enum-enum-conversion -Wno-error=implicit-fallthrough -Wno-error=sizeof-array-div -Wno-error=reorder-init-list -Wno-error=range-loop-construct -Wno-error=deprecated-copy -Wno-error=implicit-int-float-conversion -Wno-error=inconsistent-dllimport -Wno-error=unknown-warning-option -Wno-error=abstract-final-class -Wno-error=sign-compare -Wno-error=int-in-bool-context -Wno-error=xor-used-as-pow -Wno-error=return-stack-address -Wno-error=dangling-gsl -Wno-undefined-var-template -Wno-nonportable-include-path -Wno-user-defined-warnings -Wno-unused-lambda-capture -Wno-null-pointer-arithmetic -Wno-enum-compare-switch -O2")
set(CMAKE_C_FLAGS "-static -ggdb")
set(CMAKE_CXX_FLAGS "-static -ggdb")
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_C_STANDARD 11)

add_compile_definitions(USE_NETMANAGER_PROXY)
add_compile_definitions(ENABLE_FFRT_IF_NOT_SDK)

ADD_DEFINITIONS(-DNETMGR_DEBUG)
ADD_DEFINITIONS(-DSYS_FUNC)
add_compile_definitions(USE_ARES)

include_directories(../../../../../out/generic_generic_arm_64only/general_all_phone_standard/gen/base/time/time_service/services)

include_directories(../../../../../developtools/profiler/hiebpf/include)

include_directories(../../../../../foundation/arkui/napi/interfaces/inner_api)
include_directories(../../../../../foundation/arkui/napi/interfaces/kits)
include_directories(../../../../../foundation/communication/netmanager_base/interfaces/innerkits/netconnclient/include)
include_directories(../../../../../foundation/communication/netmanager_base/interfaces/innerkits/netconnclient/include/proxy)
include_directories(../../../../../foundation/communication/netmanager_base/interfaces/innerkits/include)
include_directories(../../../../../foundation/communication/netmanager_base/services/netmanagernative/include/netsys)
include_directories(../../../../../foundation/resourceschedule/ffrt/interfaces/kits)
include_directories(../../../../../vendor/open_source/boringssl/src/include)
include_directories(${CMAKE_SOURCE_DIR}/third_party/json/include)

include_directories(../../../../../third_party/googletest/googletest/include)
include_directories(../../../../../third_party/libuv/include)
include_directories(../../../../../third_party/curl/include/)
include_directories(../../../../../third_party/node/src)
include_directories(../../../../../third_party/elfio)
include_directories(../../../../../third_party/elfio/elfio)
include_directories(../../../../../third_party/libbpf/src/)
include_directories(../../../../../third_party/cJSON/)
include_directories(../../../../../third_party/bounds_checking_function/include)
include_directories(../../../../../third_party/googletest/googlemock/include)
include_directories(../../../../../kernel/linux-5.10-lts/tools/lib/)
include_directories(../../../../../kernel/linux/patches/linux-5.10/prebuilts/usr/include)

include_directories(../../../../../foundation/systemabilitymgr/samgr/interfaces/innerkits/samgr_proxy/include)
include_directories(../../../../../foundation/systemabilitymgr/samgr/interfaces/innerkits/common/include)
include_directories(../../../../../foundation/systemabilitymgr/samgr/interfaces/innerkits/samgr_proxy/include)
include_directories(../../../../../foundation/communication/ipc/interfaces/innerkits/ipc_core/include)
include_directories(../../../../../foundation/systemabilitymgr/safwk/services/safwk/include/)
include_directories(../../../../../base/notification/common_event_service/interfaces/inner_api/)
include_directories(../../../../../base/hiviewdfx/hilog/interfaces/native/innerkits/include)
include_directories(../../../../../foundation/systemabilitymgr/samgr/interfaces/innerkits/samgr_proxy/include)
include_directories(../../../../../base/notification/eventhandler/interfaces/inner_api)

include_directories(../../../../../commonlibrary/c_utils/base/include)
include_directories(../../../../../base/usb/usb_manager/interfaces/innerkits/native/include)
include_directories(../../../../../base/usb/usb_manager/utils/native/include)
include_directories(../../../../../base/security/access_token/interfaces/innerkits/accesstoken/include)
include_directories(../../../../../base/security/access_token/interfaces/innerkits/nativetoken/include)
include_directories(../../../../../base/security/access_token/interfaces/innerkits/token_setproc/include)
include_directories(../../../../../base/hiviewdfx/hisysevent/interfaces/native/innerkits/hisysevent/include)
include_directories(../../../../../base/hiviewdfx/hiappevent/interfaces/native/inner_api/include)
include_directories(../../../../../base/hiviewdfx/hitrace/interfaces/native/innerkits/include/hitrace_meter)
include_directories(../../../../../base/hiviewdfx/hitrace/interfaces/native/innerkits/include)

add_subdirectory(rcp)
