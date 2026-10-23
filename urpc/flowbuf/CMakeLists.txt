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

cmake_minimum_required(VERSION 3.14.1)

project(flowbuf)

set(CMAKE_MODULE_PATH "${CMAKE_MODULE_PATH}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
set(CMAKE_C_COMPILER "/usr/bin/gcc")

if (UNIX)
    set(CMAKE_FLAGS_PUBILC " -Wall -Werror -Wfloat-equal -Wtrampolines -g -O2 -rdynamic \
        -Wextra -Wno-ignored-qualifiers -Wformat=2 -Wdate-time -Wswitch-default -Wshadow -Wconversion \
        -Wcast-qual -Wcast-align -Wvla -Wunused -Wundef \
        -fno-common -freg-struct-return -fstrong-eval-order \
        -pipe -Wl,-Bsymbolic -Wl,--no-undefined \
        -Wl,-z,noexecstack,-z,relro,-z,now \
        -fno-strict-aliasing -fstack-protector-all -D_FORTIFY_SOURCE=2 -fPIE -pie -fPIC -fdebug-prefix-map=old=new")
    set(CMAKE_CXX_SPECIFIC_FLAGS " -Wnon-virtual-dtor -Wdelete-non-virtual-dtor -Woverloaded-virtual")
else ()
    set(CMAKE_FLAGS_PUBILC " -Wall -Werror -Wfloat-equal -Wtrampolines -g -O2 \
    -Wextra -Wno-ignored-qualifiers -Wformat=2 -Wdate-time -Wswitch-default -Wshadow -Wconversion \
    -Wcast-qual -Wcast-align -Wvla -Wunused -Wundef \
    -fno-common -freg-struct-return -fstrong-eval-order \
    -pipe -Wl,-Bsymbolic -Wl,--no-undefined \
    -Wl,--dynamicbase,--no-seh,--nxcompat,--export-all-symbols \
    -fno-strict-aliasing -fstack-protector-all -D_FORTIFY_SOURCE=2 \
    -static-libstdc++ -static-libgcc -fdebug-prefix-map=old=new")
    set(CMAKE_CXX_SPECIFIC_FLAGS " -Wnon-virtual-dtor -Wdelete-non-virtual-dtor -Woverloaded-virtual")
endif (UNIX)

# RELEASE ENABLE
if("${RELEASE}" STREQUAL "enable")
    string(REPLACE "-g" "" CMAKE_FLAGS_PUBILC "${CMAKE_FLAGS_PUBILC}")
    set(CMAKE_FLAGS_PUBILC "${CMAKE_FLAGS_PUBILC} -ftrapv -s")
endif("${RELEASE}" STREQUAL "enable")

# ASAN ENABLE
if("${ASAN}" STREQUAL "enable")
    set(CMAKE_FLAGS_ASAN "-fsanitize=address -fsanitize-recover=address -fsanitize=leak -fno-omit-frame-pointer")
    set(CMAKE_FLAGS_PUBILC "${CMAKE_FLAGS_PUBILC} ${CMAKE_FLAGS_ASAN}")
else ()
    set(CMAKE_FLAGS_ASAN "")
endif("${ASAN}" STREQUAL "enable")

# CODE_COVERAGE ENABLE
if("${CODE_COVERAGE}" STREQUAL "enable")
    set(CMAKE_FLAGS_COVERAGE "-fprofile-arcs -ftest-coverage")
    set(CMAKE_FLAGS_PUBILC "${CMAKE_FLAGS_PUBILC} ${CMAKE_FLAGS_COVERAGE}")
else ()
    set(CMAKE_FLAGS_COVERAGE "")
endif("${CODE_COVERAGE}" STREQUAL "enable")

# FUZZ ENABLE
if("${FUZZ}" STREQUAL "enable")
    set(CMAKE_FLAGS_PUBILC "${CMAKE_FLAGS_PUBILC} ${CMAKE_FLAGS_ASAN} ${CMAKE_FLAGS_COVERAGE} -fdump-rtl-expand")
endif("${FUZZ}" STREQUAL "enable")

if("${CMAKE_HOST_SYSTEM_PROCESSOR}" STREQUAL "aarch64")
    set(CMAKE_C_FLAGS "${CMAKE_FLAGS_PUBILC} -std=gnu11")
    set(CMAKE_CXX_FLAGS "${CMAKE_FLAGS_PUBILC} ${CMAKE_CXX_SPECIFIC_FLAGS} -std=c++11")
else()
    set(CMAKE_C_FLAGS "${CMAKE_FLAGS_PUBILC} -std=gnu11")
    set(CMAKE_CXX_FLAGS "${CMAKE_FLAGS_PUBILC} ${CMAKE_CXX_SPECIFIC_FLAGS} -std=c++11")
endif()

# include envs
set (FLOWBUF_DIR ${CMAKE_CURRENT_LIST_DIR})

add_subdirectory(src)

aux_source_directory(${FLOWBUF_DIR}/src FLOWBUF_SOURCE_DIR)

include_directories(
     ${FLOWBUF_DIR}/include
     ${FLOWBUF_DIR}/include/cmdline
     ${FLOWBUF_DIR}/include/generator
     ${FLOWBUF_DIR}/include/idl_parser
     ${FLOWBUF_DIR}/../platform/huawei_secure_c/include
)

add_executable (flowc
     ${FLOWBUF_SOURCE_DIR}
)
target_link_libraries(flowc -lpthread cmdline idl_parser generator)
target_link_libraries(flowc -lpthread /usr/lib64/libsecurec.a)

if (WIN32)
target_link_libraries(flowc shlwapi.dll)
endif (WIN32)

install (TARGETS flowc DESTINATION bin)

if("${CPP}" STREQUAL "enable")
    set(CPP_HEADER_FILE
        "${FLOWBUF_DIR}/exports/cpp/flowbuffer.h"
    )
    install(FILES ${CPP_HEADER_FILE} DESTINATION include/umdk/flowbuf/cpp)
endif()

set(EXPORTS_FILES
    "${FLOWBUF_DIR}/exports/any.fb"
    "${FLOWBUF_DIR}/exports/empty.fb"
)
install(FILES ${EXPORTS_FILES} DESTINATION include/umdk/flowbuf)