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

#ifndef OURCE_GENERATE_CPP_H
#define OURCE_GENERATE_CPP_H

#include <string>
#include <fstream>
#include <memory>
#include "flowbuf_descriptor.h"
#include "flowbuf_generator.h"

namespace flowbuf {
namespace urpc_l {
class CppUrpcLGenerator : public FlowbufGenerator {
public:
    CppUrpcLGenerator() : FlowbufGenerator() {}
    bool generate_onefile(const FileDesc &fd, const std::string &output_path) override;

private:
    std::string m_out_path;
    std::string m_file_name;
    std::string m_namespace;
    std::fstream m_head_code_fs;
    std::fstream m_impl_code_fs;
};
}
}
#endif
