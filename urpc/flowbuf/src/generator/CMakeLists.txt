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

set(MODULE_NAME generator)

aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR} GENERATOR_SOURCE_DIR)
aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/cpp/cpp_common CPP_COMMON_SOURCE_DIR)
aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/cpp/urpc_l CPP_URPC_L_SOURCE_DIR)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../../include/${MODULE_NAME}
    ${CMAKE_CURRENT_SOURCE_DIR}/../../include/idl_parser
    ${CMAKE_CURRENT_SOURCE_DIR}/../../exports/cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/cpp/cpp_common
    ${CMAKE_CURRENT_SOURCE_DIR}/cpp/urpc_l
)

add_library(
    ${MODULE_NAME}
    STATIC
    ${GENERATOR_SOURCE_DIR}
    ${CPP_COMMON_SOURCE_DIR}
    ${CPP_URPC_L_SOURCE_DIR}
)