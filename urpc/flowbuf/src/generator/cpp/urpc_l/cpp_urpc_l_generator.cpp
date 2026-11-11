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

#include "cpp_urpc_l_generator.h"
#include <fstream>
#include <string>
#include "flowbuf_descriptor.h"
#include "flowbuf_common.h"
#include "cpp_common.h"
#include "cpp_urpc_l_processor.h"
using namespace std;
namespace flowbuf {
namespace urpc_l {
bool CppUrpcLGenerator::generate_onefile(const FileDesc &fd, const string &outputPath)
{
    m_fileName = fd.get_name();
    m_namespace = fd.get_package();
    m_outPath = outputPath;
    if (!check_service_legitimate(fd)) {
        return false;
    }

    if (!open_file(m_headCodeFs, m_outPath + m_fileName + ".urpc.fb.h")) {
        return false;
    }

    if (!open_file(m_implCodeFs, m_outPath + m_fileName + ".urpc.fb.cpp")) {
        close_file(m_headCodeFs);
        return false;
    }

    shared_ptr<FileDesc> file_desc = make_shared<FileDesc>(fd);
    CppUrpcLProcessor processor(file_desc);
    if (!processor.GenerateCode()) {
        close_file(m_headCodeFs);
        close_file(m_implCodeFs);
        return false;
    }

    m_headCodeFs << CppCommon::GenerateCopyright();
    m_implCodeFs << CppCommon::GenerateCopyright();
    m_headCodeFs << processor.GetHeadCode();
    m_implCodeFs << processor.GetImplCode();

    return !m_err;
}
}
}