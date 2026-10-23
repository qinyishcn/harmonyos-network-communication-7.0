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
LONG_OPTIONS="all,asan,cover,debug,cpp,flowc,windows,install"
function usage()
{
    echo "Usage:"
    echo "$0   [options]"
    echo "--all                         Enable All languages compilation"
    echo "--asan                        Enable Asan compilation"
    echo "--cover                       Enable UT coverage"
    echo "--debug                       Enable Debug build type"
    echo "--cpp                         Specify the installation type as cpp"
    echo "--flowc                       Enable flowc"
    echo "--windows                     Enable windows build type"
    echo "--install                     Execute make install command"
}

## Compile flowc
function build_flowc()
{
    if [ ! -z "$OUTPATH" ]; then
        rm -rf $OUTPATH
    fi
    mkdir -p $OUTPATH
    cd $OUTPATH

    echo ${CMAKE_ARGS[@]}
    cmake .. ${CMAKE_ARGS[@]}
    make VERBOSE=1 -j
    if [ "$INSTALL_ENABLE" == "enable" ]; then
        make install
    fi
}

## Compile cpp library
function build_cpp()
{
    cd $ROOTPATH/exports/cpp/
    if [ ! -z build ]; then
        rm -rf build
    fi
    mkdir build
    cd build

    echo ${CMAKE_LIBRARY_ARGS[@]}
    cmake .. ${CMAKE_LIBRARY_ARGS[@]}
    make VERBOSE=1 -j
}