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

#include "cpp_generator.h"
#include <unistd.h>
#include <algorithm>
#include <iostream>
#include <sstream>
#include "cpp_processor.h"
#include "cpp_msg_processor.h"
#include "cpp_oneof_processor.h"
#include "cpp_common.h"

namespace flowbuf {
namespace cpp {

void CppGenerator::generate_headinfo(const FileDesc &fd)
{
    m_head_fs << "// This .h file is auto generate by flowbuf" << std::endl;
    m_impl_fs << "// This .cpp file is auto generate by flowbuf" << std::endl;
    m_include_macro = fd.get_name();
    (void)transform(m_include_macro.begin(), m_include_macro.end(), m_include_macro.begin(), ::toupper);
    m_include_macro += "_FB_H";
    m_impl_fs << "#include \"" + fd.get_name() + ".fb.h\"\n" << std::endl;
    m_impl_fs << "using namespace flowbuf;\n\n";

    m_head_fs << "#ifndef " << m_include_macro << std::endl;
    m_head_fs << "#define " << m_include_macro << std::endl;
    m_head_fs << std::endl;
    m_head_fs << "#include <securec.h>" << std::endl;
    m_head_fs << "#include <vector>\n#include <map>\n#include <string>\n#include <limits>\n" << std::endl;
    m_head_fs << "#include \"flowbuffer.h\"" << std::endl;
    m_head_fs << CppCommon::get_fd_includes(fd);
    m_head_fs << std::endl;

    m_namespace_info = CppCommon::get_namespace_info(fd.get_package());
    m_head_fs << m_namespace_info.namespace_begin + "\nusing namespace flowbuf;\n"<< std::endl;
    m_impl_fs << m_namespace_info.namespace_begin << std::endl;
}

void CppGenerator::generate_class_define(const FileDesc &fd)
{
    for (uint32_t i = 0; i < fd.oneof_count(); i++) {
        auto oneof_desc = fd.lookup_oneof(i);
        m_head_fs << "class " + CppCommon::get_real_full_name(oneof_desc->get_fullname()) + ";\n";
    }

    for (uint32_t i = 0; i < fd.message_count(); i++) {
        auto message_desc = fd.lookup_message(i);
        m_head_fs << "class " << CppCommon::get_real_full_name(message_desc->get_fullname()) + ";\n";
    }

    m_head_fs << "\n";
}

void CppGenerator::generate_enum(const FileDesc &fd)
{
    for (uint32_t i = 0; i < fd.enum_count(); i++) {
        std::shared_ptr<EnumDesc> enums = fd.lookup_enum(i);
        if (enums->field_count() == 0) {
            continue;
        }

        std::string fullname = enums->get_fullname();
        std::string prefix = CppCommon::get_enum_prefix(fullname);

        std::string real_full_name = CppCommon::get_real_full_name(fullname);
        m_head_fs << "enum " << real_full_name << " : int {" << std::endl;

        /* find the MAX,MIN field to generate MAX,MIN define */
        int max_eid = INT32_MIN;
        int min_eid = INT32_MAX;
        std::shared_ptr<EnumFieldDesc> max_field;
        std::shared_ptr<EnumFieldDesc> min_field;

        /* generate enum definition */
        for (uint32_t j = 0; j < enums->field_count(); j++) {
            std::shared_ptr<EnumFieldDesc> enum_field = enums->lookup_field(j);

            m_head_fs << "    " << prefix + enum_field->get_name() << " = " << enum_field->get_id() << ",\n";
            if (enum_field->get_id() >= max_eid) {
                max_field = enum_field;
                max_eid = enum_field->get_id();
            }

            if (enum_field->get_id() <= min_eid) {
                min_field = enum_field;
                min_eid = enum_field->get_id();
            }
        }
        m_head_fs << "};\n" << std::endl;

        /* generate MAX, MIN definition */
        m_head_fs << "constexpr " << real_full_name << " " << real_full_name << "_MIN = " <<
            prefix + min_field->get_name() << ";\n";
        m_head_fs << "constexpr " << real_full_name << " " << real_full_name << "_MAX = " <<
            prefix + max_field->get_name() << ";\n";
    }
}

void CppGenerator::generate_oneof(const FileDesc &fd)
{
    for (uint32_t i = 0; i < fd.oneof_count(); i++) {
        std::shared_ptr<FileDesc> file_desc = std::make_shared<FileDesc>(fd);
        CppOneofProcessor processor(file_desc, fd.lookup_oneof(i));
        if (!processor.generate_code()) {
            m_err = true;
            return;
        }
        m_head_fs << processor.get_head_code() << std::endl;
        m_impl_fs << processor.get_impl_code() << std::endl;
    }
}

void CppGenerator::generate_message(const FileDesc &fd)
{
    for (uint32_t i = 0; i < fd.message_count(); i++) {
        std::shared_ptr<FileDesc> file_desc = std::make_shared<FileDesc>(fd);
        CppMsgProcessor processor(file_desc, fd.lookup_message(i));
        if (!processor.generate_code()) {
            m_err = true;
            return;
        }
        m_head_fs << processor.get_head_code() << std::endl;
        m_impl_fs << processor.get_impl_code() << std::endl;
    }
}

void CppGenerator::generate_tail()
{
    m_head_fs << m_namespace_info.namespace_end;
    m_head_fs << "#endif" << " // " << m_include_macro;
    m_impl_fs << m_namespace_info.namespace_end;
}

bool CppGenerator::generate_onefile(const FileDesc &fd, const std::string &output_path)
{
    if (!output_path.empty() && access(output_path.data(), W_OK) == -1) {
        std::cout << "file path not exist" << std::endl;
        return false;
    }

    if (!open_files(fd, output_path)) {
        return false;
    }

    m_head_fs << CppCommon::generate_copyright();
    m_impl_fs << CppCommon::generate_copyright();
    generate_headinfo(fd);
    generate_class_define(fd);
    generate_enum(fd);
    generate_oneof(fd);
    generate_message(fd);
    generate_tail();

    close_file(m_head_fs);
    close_file(m_impl_fs);

    return !m_err;
}

bool CppGenerator::open_files(const FileDesc &fd, const std::string &output_path)
{
    std::string head_file_path = output_path + fd.get_name() + ".fb.h";
    std::string impl_file_path = output_path + fd.get_name() + ".fb.cpp";

    if (!open_file(m_head_fs, head_file_path)) {
        return false;
    }

    if (!open_file(m_impl_fs, impl_file_path)) {
        return false;
    }

    return true;
}

}
}