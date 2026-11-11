#!/usr/bin/env python
# -*- coding: utf-8 -*-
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

# This file is needed to generate arkweb.js from arkweb.ts

import os
import shutil
import argparse
import subprocess


def run_command(in_cmd):
    print(" ".join(in_cmd))
    proc = subprocess.Popen(in_cmd, stdout=subprocess.PIPE,
                            stderr=subprocess.PIPE,
                            universal_newlines=True,
                            shell=False)
    stdout, stderr = proc.communicate()
    if stdout != "":
        raise Exception(stdout)


if __name__ == '__main__':
    PARSER_INST = argparse.ArgumentParser()
    PARSER_INST.add_argument('--dst-file',
                             help='the converted target file')
    PARSER_INST.add_argument('--module-path',
                             help='the module path')
    PARSER_INST.add_argument('--out-file',
                             help='js output file')
    PARSER_INST.add_argument('--out-filePath',
                             help='js output filePath')
    PARSER_INST.add_argument('--relative-path',
                             help='the code root path relative the root_build_dir')
    INPUT_ARGUMENTS = PARSER_INST.parse_args()

    BUILD_PATH = os.path.abspath(os.path.join(os.getcwd(), INPUT_ARGUMENTS.relative_path))
    print("BUILD_PATH: " + BUILD_PATH)

    # Look at this path, it is the path where the prebuilts located
    NODE_PATH = os.path.join(BUILD_PATH, 'prebuilts', 'build-tools', 'common', 'nodejs', 'current', 'bin', 'node')
    NODE_PATH = os.path.abspath(NODE_PATH)
    print("NODE_PATH: " + NODE_PATH)
    if not os.path.exists(NODE_PATH):
        raise Exception('error:NO such file or directory')
    # Look at this path, it is the path where the third_party located

    TSC_PATH = os.path.join(BUILD_PATH, 'third_party', 'typescript', 'bin', 'tsc')
    TSC_PATH = os.path.abspath(TSC_PATH)
    print("TSC_PATH: " + TSC_PATH)
    if not os.path.exists(TSC_PATH):
        raise Exception('error:NO such file or directory')

    MODULE_PATH = ("%s" + INPUT_ARGUMENTS.module_path) % BUILD_PATH
    print("MODULE_PATH: " + MODULE_PATH)
    os.chdir(MODULE_PATH)

    print("out_filePath: " + INPUT_ARGUMENTS.out_filePath)
    CMD_INST = [NODE_PATH, TSC_PATH, "--outDir", INPUT_ARGUMENTS.out_filePath]
    run_command(CMD_INST)

    print("out_file: " + INPUT_ARGUMENTS.out_file)
    print("dst_file: " + INPUT_ARGUMENTS.dst_file)
    if not os.path.exists(INPUT_ARGUMENTS.out_file):
        raise Exception('error:NO such file or directory')
    CMD_INST = shutil.copy(INPUT_ARGUMENTS.out_file, INPUT_ARGUMENTS.dst_file)

    shutil.rmtree(INPUT_ARGUMENTS.out_filePath)
    exit(0)
