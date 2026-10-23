#!/bin/bash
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

set -e

# shellcheck disable=SC2046
export ROOTPATH=$(cd "$(dirname "${BASH_SOURCE[0]}")"; pwd )
export OUTPATH=${ROOTPATH}/output

export CMAKE_ARGS=(-DCMAKE_INSTALL_PREFIX=/usr)
export CMAKE_LIBRARY_ARGS=()

export INSTALL_ENABLE=""
export FLOWC_PLATFORM=""

source ${ROOTPATH}/script/build_function.sh

LONG_OPTIONS="all,asan,cover,debug,cpp,release,flowc,windows,install"
OPTIONS=$(getopt -l "$LONG_OPTIONS" -n 'build.sh' - "$@")
eval set -- "$OPTIONS"

while true; do
    case "$1" in
        --all)
            BUILD_LANGUAGE="all"
            BUILD_FLOWC="enable"
            CMAKE_ARGS+=(-DCPP=enable)
            shift
            ;;
        --asan)
            CMAKE_ARGS+=(-DCMAKE_BUILD_TYPE=Debug -DASAN=enable)
            shift
            ;;
        --cover)
            CMAKE_ARGS+=(-DCODE_COVERAGE:STRING=enable)
            shift
            ;;
        --debug)
            CMAKE_ARGS+=(-DCMAKE_BUILD_TYPE=Debug)
            shift
            ;;
        --cpp)
            BUILD_LANGUAGE="cpp"
            BUILD_FLOWC="enable"
            CMAKE_ARGS+=(-DCPP=enable)
            shift
            ;;
        --release)
            CMAKE_ARGS+=(-DRELEASE=enable)
            shift
            ;;
        --flowc)
            BUILD_FLOWC="enable"
            shift
            ;;
        --windows)
            BUILD_FLOWC="enable"
            FLOWC_PLATFORM="windows"
            CMAKE_ARGS+=(-DCMAKE_TOOLCHAIN_FILE=../mingw.cmake)
            shift
            ;;
        --install)
            BUILD_FLOWC="enable"
            INSTALL_ENABLE="enable"
            shift
            ;;
        --)
            shift
            break
            ;;
        *)
            usage
            exit 1
            ;;
    esac
done

if [ "$BUILD_FLOWC" == "enable" ]; then
    build_flowc
fi

if [ "$BUILD_LANGUAGE" == "all" ]; then
    build_cpp
else
    if [ "$BUILD_LANGUAGE" == "cpp" ]; then
        build_cpp
    fi
fi