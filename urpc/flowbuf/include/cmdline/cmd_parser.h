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

#ifndef __CMD_PARSER_H__
#define __CMD_PARSER_H__

#include <map>
#include <vector>
#include <unordered_set>
#include <string>

namespace flowbuf {
class CmdParser {
public:
    CmdParser();
    ~CmdParser();
    bool parse_cmdline(int argc, char* argv[]);
    std::string idl_dir();
    std::string out_dir();
    std::string code_type();
    std::string generator_type();
    std::vector<std::string> idl_files();
    bool is_proto() const;

private:
    bool check_all_param();
    bool check_integrity();
    bool check_file_exists();
    void show_help();
    bool end_with(const std::string str, char c) const;

    std::unordered_set<std::string> m_supported_code_type;
    std::unordered_set<std::string> m_supported_generator_type;
    std::map<std::string, std::string> m_parameters;
    std::string m_executable_name;
    std::vector<std::string> m_files;
    bool m_is_proto;
};
}
#endif