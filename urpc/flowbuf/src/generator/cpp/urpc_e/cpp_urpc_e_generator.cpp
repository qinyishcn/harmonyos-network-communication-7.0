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

void CppUrpcEGenerator::generate_conditional_compilation_macros(int32_t index)
{
    string upname = m_file_name;
    (void)transform(upname.begin(), upname.end(), upname.begin(), ::toupper);
    if (index == FILE_BEGIN) {
        m_head_code_fs << "#ifndef " << upname << "_URPC_FB_H\n";
        m_head_code_fs << "#define " << upname << "_URPC_FB_H\n\n";
    } else if (index == FILE_END) {
        m_head_code_fs << "#endif";
    } else {
        return;
    }
}

void CppUrpcEGenerator::generate_includes(const FileDesc &fd)
{
    m_impl_code_fs << "#include \"" << m_file_name << ".urpc.fb.h\"\n\n";
    m_head_code_fs << "#include \"cpp_ext/urpc_cpp.h\"\n";
    // if file contains no message, no .fb.h files should be included
    if (fd.message_count() > 0) {
        m_head_code_fs << "#include \"" << m_file_name << ".fb.h\"\n";
    }
    m_head_code_fs << CppCommon::get_fd_includes(fd) << "\n";
}

void CppUrpcEGenerator::generate_namespace(int32_t index)
{
    auto namespace_info = CppCommon::get_namespace_info(m_namespace);
    if (index == FILE_BEGIN) {
        m_head_code_fs << namespace_info.namespace_begin << "\n";
        m_impl_code_fs << namespace_info.namespace_begin << "\n\n";
    } else if (index == FILE_END) {
        m_head_code_fs << namespace_info.namespace_end;
        m_impl_code_fs << namespace_info.namespace_end;
    } else {
        return;
    }
}

bool CppUrpcEGenerator::generate_onefile(const FileDesc &fd, const std::string &output_path)
{
    m_file_name = fd.get_name();
    m_namespace = fd.get_package();
    m_out_path = output_path;

    if (!check_service_legitimate(fd)) {
        return false;
    }

    if (!open_file(m_head_code_fs, m_out_path + m_file_name + ".urpc.fb.h")) {
        return false;
    }

    if (!open_file(m_impl_code_fs, m_out_path + m_file_name + ".urpc.fb.cpp")) {
        close_file(m_head_code_fs);
        return false;
    }

    m_head_code_fs << CppCommon::generate_copyright();
    m_impl_code_fs << CppCommon::generate_copyright();
    generate_conditional_compilation_macros(FILE_BEGIN);
    generate_includes(fd);
    generate_namespace(FILE_BEGIN);
    shared_ptr<FileDesc> file_desc = make_shared<FileDesc>(fd);
    CppUrpcEProcessor processor(file_desc);
    if (!processor.generate_code()) {
        close_file(m_head_code_fs);
        close_file(m_impl_code_fs);
        return false;
    }

    m_head_code_fs << processor.get_head_code();
    m_impl_code_fs << processor.get_impl_code();

    generate_namespace(FILE_END);
    generate_conditional_compilation_macros(FILE_END);

    close_file(m_head_code_fs);
    close_file(m_impl_code_fs);

    return !m_err;
}
}
}
