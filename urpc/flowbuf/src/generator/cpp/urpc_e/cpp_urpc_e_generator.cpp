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

#include "cpp_common.h"
#include "flowbuf_common.h"
#include "cpp_urpc_e_processor.h"
#include "cpp_urpc_e_generator.h"

using namespace std;
namespace flowbuf {
namespace urpc_e {

const int32_t FILE_BEGIN = 0;
const int32_t FILE_END = 1;

bool CppUrpcEGenerator::is_stream(const FileDesc &fd) const
{
    for (uint32_t i = 0; i < fd.service_count(); i++) {
        shared_ptr<ServiceDesc> service = fd.lookup_service(i);
        for (uint32_t j = 0; j < service->method_count(); j++) {
            shared_ptr<MethodDesc> method = service->lookup_method(j);
            if (!(method->is_stream(MethodDesc::TYPE_REQUEST) || method->is_stream(MethodDesc::TYPE_REPLY))) {
                continue;
            }
            return true;
        }
    }
    return false;
}

void CppUrpcEGenerator::GenerateConditionalCompilationMacros(int32_t index)
{
    string upname = m_fileName;
    (void)transform(upname.begin(), upname.end(), upname.begin(), ::toupper);
    if (index == FILE_BEGIN) {
        m_headCodeFs << "#ifndef " << upname << "_URPC_FB_H\n";
        m_headCodeFs << "#define " << upname << "_URPC_FB_H\n\n";
    } else if (index == FILE_END) {
        m_headCodeFs << "#endif";
    } else {
        return;
    }
}

void CppUrpcEGenerator::generate_includes(const FileDesc &fd)
{
    m_implCodeFs << "#include \"" << m_fileName << ".urpc.fb.h\"\n\n";
    m_headCodeFs << "#include \"cpp_ext/urpc_cpp.h\"\n";
    // if file contains no message, no .fb.h files should be included
    if (fd.message_count() > 0) {
        m_headCodeFs << "#include \"" << m_fileName << ".fb.h\"\n";
    }
    m_headCodeFs << CppCommon::get_fd_includes(fd) << "\n";
}

void CppUrpcEGenerator::GenerateNamespace(int32_t index)
{
    auto namespace_info = CppCommon::GetNamespaceInfo(m_namespace);
    if (index == FILE_BEGIN) {
        m_headCodeFs << namespace_info.namespaceBegin << "\n";
        m_implCodeFs << namespace_info.namespaceBegin << "\n\n";
    } else if (index == FILE_END) {
        m_headCodeFs << namespace_info.namespaceEnd;
        m_implCodeFs << namespace_info.namespaceEnd;
    } else {
        return;
    }
}

bool CppUrpcEGenerator::generate_onefile(const FileDesc &fd, const std::string &outputPath)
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

    m_headCodeFs << CppCommon::GenerateCopyright();
    m_implCodeFs << CppCommon::GenerateCopyright();
    GenerateConditionalCompilationMacros(FILE_BEGIN);
    generate_includes(fd);
    GenerateNamespace(FILE_BEGIN);
    shared_ptr<FileDesc> file_desc = make_shared<FileDesc>(fd);
    CppUrpcEProcessor processor(file_desc);
    if (!processor.GenerateCode()) {
        close_file(m_headCodeFs);
        close_file(m_implCodeFs);
        return false;
    }

    m_headCodeFs << processor.GetHeadCode();
    m_implCodeFs << processor.GetImplCode();

    GenerateNamespace(FILE_END);
    GenerateConditionalCompilationMacros(FILE_END);

    close_file(m_headCodeFs);
    close_file(m_implCodeFs);

    return !m_err;
}
}
}
