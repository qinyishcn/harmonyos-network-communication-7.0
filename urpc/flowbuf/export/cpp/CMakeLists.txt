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

cmake_minimum_required(VERSION 3.12)

set(MODULE_NAME flowbuffer)

aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR} FLOWBUF_SOURCE_DIR)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if("${FLOWBUF_LIBRARY_PLATFORM}" STREQUAL "android")
    include_directories(
        ${CMAKE_CURRENT_SOURCE_DIR}/ndk/include
    )
    link_directories(${CMAKE_CURRENT_SOURCE_DIR}/ndk/lib64)

    set(CMAKE_CXX_FLAGS  "-Wno-unused-command-line-argument -fstack-protector-all -D_FORTIFY_SOURCE=2 -O2 -ftrapv -s")
elseif("${FLOWBUF_LIBRARY_PLATFORM}" STREQUAL "ohos")
    set(CMAKE_CXX_FLAGS  "-Wno-unused-command-line-argument -fstack-protector-all -D_FORTIFY_SOURCE=2 -O2 -ftrapv -s")
elseif("${FLOWBUF_LIBRARY_PLATFORM}" STREQUAL "ohos_hwasan")
    set(CMAKE_CXX_FLAGS  "-Wno-unused-command-line-argument -fstack-protector-all -D_FORTIFY_SOURCE=2 -O2 -ftrapv -s \
        -shared-libsan -fsanitize=hwaddress -fno-emulated-tls -mllvm -hwasan-globals=0 -fno-lto \
        -fno-whole-program-vtables")
endif()

add_library(${MODULE_NAME} SHARED ${FLOWBUF_SOURCE_DIR})

if("${FLOWBUF_LIBRARY_PLATFORM}" STREQUAL "android")
    target_link_libraries(${MODULE_NAME} csec_hw)
elseif("${FLOWBUF_LIBRARY_PLATFORM}" STREQUAL "ohos" OR
    "${FLOWBUF_LIBRARY_PLATFORM}" STREQUAL "ohos_hwasan")
    target_link_libraries(${MODULE_NAME} sec_shared.z)
else()
    target_link_libraries(${MODULE_NAME} libsecurec.a)
endif()

install(TARGETS ${MODULE_NAME} DESTINATION /usr/lib64)