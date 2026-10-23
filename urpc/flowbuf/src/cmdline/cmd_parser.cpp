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

#include "cmd_parser.h"

#include <fstream>
#include <iostream>
#include <getopt.h>
#include <climits>
#ifdef _WIN32
#include <windows.h>
#include "shlwapi.h"
#endif

using namespace flowbuf;
using namespace std;

static const char INPUT_DIR[] = "input_dir";
static const char OUT_DIR[] = "out_dir";
static const char CODE_TYPE[] = "code_type";
static const char GENERATOR_TYPE[] = "generator_type";
static const char HELP[] = "help";
static const char PROTO[] = "proto";
static const char FB_FILE_APPENDIX[] = ".fb";
static const char PROTO_FILE_APPENDIX[] = ".proto";

#ifdef _WIN32
static const char SLASH = '\\';
#else
static const char SLASH = '/';
#endif


CmdParser::CmdParser()
    :m_supported_code_type({"cpp"}),
    m_supported_generator_type({"urpc_l"}),
    m_parameters({{"i", ""}, {"o", ""}, {"t", ""}, {"g", ""}, {"h", ""}, {"p", ""}}),
    m_is_proto(false)
{
}

CmdParser::~CmdParser()
{
}

bool CmdParser::parse_cmdline(int argc, char* argv[])
{
    if (argc < 1) {
        cout << "Error: the number of arguments must be more than 0" << endl;
        return false;
    }

    m_files.clear();
    m_executable_name = argv[0];
    map<string, string> params = {{"i", ""}, {"o", ""}, {"t", ""}, {"g", ""}, {"h", ""}, {"p", ""}};
    m_parameters.swap(params);
    optind = 1;

    const char* const short_options = "i:t:o:g:hp";
    struct option long_options[] = {
        { INPUT_DIR, required_argument, nullptr, 'i' },
        { OUT_DIR, required_argument, nullptr, 'o' },
        { CODE_TYPE, required_argument, nullptr, 't' },
        { GENERATOR_TYPE, required_argument, nullptr, 'g' },
        { HELP, no_argument, nullptr, 'h' },
        { PROTO, no_argument, nullptr, 'p' },
        { nullptr, 0, nullptr, 0},
    };

    int c = -1;
    while ((c = getopt_long(argc, argv, short_options, long_options, nullptr)) != -1) {
        string key(1, static_cast<char>(c));
        if (m_parameters.find(key) != m_parameters.cend()) {
            if (key == "t" && m_supported_code_type.count(optarg) == 0) {
                cout << "Error: code type[" << optarg << "] not supported" << endl;
                return false;
            }

            if (key == "g" && m_supported_generator_type.count(optarg) == 0) {
                cout << "Error: generator type[" << optarg << "] not supported" << endl;
                return false;
            }

            if (key == "h") {
                show_help();
                return true;
            }

            if (key == "p") {
                m_is_proto = true;
            } else {
                m_parameters[key] = string(optarg);
            }
        }
    }

    for (auto i = optind; i < argc; ++i) {
        m_files.emplace_back(string(argv[i]));
    }

    return check_all_param();
}

string CmdParser::idl_dir()
{
    string dir = m_parameters["i"];

    if (!dir.empty() && !end_with(dir, SLASH)) {
        dir.push_back(SLASH);
    }

    return dir;
}

string CmdParser::out_dir()
{
    string dir = m_parameters["o"];

    if (!dir.empty() && !end_with(dir, SLASH)) {
        dir.push_back(SLASH);
    }

    return dir;
}

string CmdParser::code_type()
{
    return m_parameters["t"];
}

string CmdParser::generator_type()
{
    return m_parameters["g"];
}

vector<string> CmdParser::idl_files()
{
    auto dir = idl_dir();

    vector<string> res;
    for (auto const& file : m_files) {
        auto path = dir + file;
        res.emplace_back(path);
    }

    return res;
}

bool CmdParser::is_proto() const
{
    return m_is_proto;
}

void CmdParser::show_help()
{
    cout << "Usage: " << m_executable_name << " [OPTION] FB_FILES";
    cout << "    e.g. " << m_executable_name << " -i./ -o./ -tcpp -gurpc_l test.fb";
    cout << R"(
    Parse FB_FILES and generate output based on the options given:
    -iPATH, --input_dir=PATH            Specify the directory in which to search for
                                        imports. If not given, the current working
                                        directory is used.

    -oPATH, --out_dir=PATH              Specify the directory into which source files will
                                        be genereted. If not given, the current working
                                        directory is used.

    -h, --help                          Show this text and exit.

    -tTYPE, --code_type=TYPE            Specify which code type will be generated, and
                                        the directory into which the generated files
                                        will be generated. TYPE can be cpp.

    -gTYPE, --generator_type=TYPE       Specify generator type. TYPE must be urpc_l.

    -p, --proto                         Input is a .proto, translate to .fb.

)";
}

bool CmdParser::check_all_param()
{
    return check_integrity() && check_file_exists();
}

bool CmdParser::check_integrity()
{
    if (is_proto()) {
        if (!m_parameters[string("t")].empty() or !m_parameters[string("g")].empty()) {
            cout << "cannot generate code directly from .proto files" << endl;
            return false;
        }
        return true;
    }

    if (m_parameters[string("t")].empty()) {
        cout << "Error: code type not specified" << endl;
        return false;
    }

    return true;
}

bool CmdParser::check_file_exists()
{
    if (m_files.empty()) {
        cout << "Error: no IDL files specified" << endl;
        return false;
    }

    for (auto const& file : m_files) {
        auto pos = file.find_last_of('.');
        if (pos == string::npos) {
            cout << "Error: file appendix not found" << endl;
            return false;
        }

        if (is_proto()) {
            if (file.substr(pos) != PROTO_FILE_APPENDIX) {
                cout << "Error: file appendix wrong" << endl;
                return false;
            }
        } else if (file.substr(pos) != FB_FILE_APPENDIX) {
            cout << "Error: file appendix wrong" << endl;
            return false;
        }
    }

    auto files = idl_files();
    for (auto const& file_path : files) {
#ifdef _WIN32
        char path[MAX_PATH] = {0};
        if (file_path.length() >= MAX_PATH || !PathCanonicalize(&path[0], file_path.c_str())) {
            cout << "Error: canonical file[" + file_path + "] failed" << endl;
            return false;
        }
#else
        if (file_path.size() >= PATH_MAX) {
            cout << "Error: file[" + file_path + "] path too long" << endl;
            return false;
        }
        auto path = realpath(file_path.c_str(), nullptr);
        if (path == nullptr) {
            cout << "Error: canonical file[" + file_path + "] failed" << endl;
            return false;
        }
#endif

        ifstream file_stream(path);
#ifndef _WIN32
        free(path);
#endif
        if (!file_stream.is_open()) {
            cout << "Error: file[" + file_path + "] open failed" << endl;
            return false;
        }
        file_stream.close();
    }

    return true;
}

bool CmdParser::end_with(const std::string str, char c) const
{
    if (str.empty()) {
        return false;
    }
    return str[str.length() - 1] == c;
}