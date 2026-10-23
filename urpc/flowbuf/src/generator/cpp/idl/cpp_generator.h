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

#ifndef NEW_CPP_CODE_GENERATOR_H
#define NEW_CPP_CODE_GENERATOR_H

#include <string>
#include <fstream>

#include "flowbuf_generator.h"
#include "cpp_common.h"

namespace flowbuf {
namespace cpp {

class CppGenerator : public FlowbufGenerator {
public:
    bool generate_onefile(const FileDesc &fd, const std::string &output_path) override;

private:
    bool open_files(const FileDesc &fd, const std::string &output_path);
    void generate_headinfo(const FileDesc &fd);
    void generate_class_define(const FileDesc &fd);
    void generate_enum(const FileDesc &fd);
    void generate_oneof(const FileDesc &fd);
    void generate_message(const FileDesc &fd);
    void generate_tail();

    std::fstream m_head_fs;
    std::fstream m_impl_fs;
    std::string m_include_macro;
    CppCommon::PkgNamespace m_namespace_info;
};
}
}

#endif