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

#include <iostream>

#include "cmd_parser.h"
#include "flowbuf_parser.h"
#include "flowbuf_gen_fb.h"
#include "flowbuf_generator_logic.h"
#include "flowbuf_common.h"

using namespace flowbuf;
using namespace std;

int main(int argc, char *argv[])
{
    int ret = 0;

    // 1. parse cmdline
    CmdParser cmdparser;
    if (!cmdparser.parse_cmdline(argc, argv)) {
        return -1;
    }

    // 2. parse idls
    FlowbufTokenizer tokenizer;
    tokenizer.set_cmd_option(cmdparser.is_proto());
    FlowbufParser parser(tokenizer);
    parser.set_cmd_option(cmdparser.is_proto());
    vector<shared_ptr<FileDesc>> filedescs;
    if (!parser.parse_idlfiles(cmdparser.idl_files(), filedescs) || parser.has_error()) {
        return -1;
    }

    std::vector<std::string> outdirs;
    outdirs.reserve(filedescs.size());
    auto dir = cmdparser.out_dir();
    if (dir.empty()) {
        for (size_t i = 0; i < filedescs.size(); ++i) {
            auto path_name = filedescs[i]->get_path_name();
            auto pos = path_name.find_last_of(SLASH);
            if (pos != std::string::npos) {
                outdirs.emplace_back(path_name.substr(0, pos + 1));
            } else {
                outdirs.emplace_back(dir);
            }
        }
    } else {
        if (!mkdirs(dir)) {
            return -1;
        }

        for (size_t i = 0; i < filedescs.size(); ++i) {
            outdirs.emplace_back(dir);
        }
    }

    if (cmdparser.is_proto()) {
        FlowbufGenFb genfb;
        genfb.create_fbs(filedescs, outdirs);
        return 0;
    }

    // 3. generate stubs
    FlowbufGeneratorLogic logic;
    if (!logic.generate(cmdparser.code_type(), cmdparser.generator_type(), filedescs, outdirs)) {
        return -1;
    }

    return ret;
}
