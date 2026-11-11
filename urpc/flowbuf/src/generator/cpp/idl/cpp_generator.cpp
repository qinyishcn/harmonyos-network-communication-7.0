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
    m_headFs << "// This .h file is auto generate by flowbuf" << std::endl;
    m_implFs << "// This .cpp file is auto generate by flowbuf" << std::endl;
    m_includeMacro = fd.get_name();
    (void)transform(m_includeMacro.begin(), m_includeMacro.end(), m_includeMacro.begin(), ::toupper);
    m_includeMacro += "_FB_H";
    m_implFs << "#include \"" + fd.get_name() + ".fb.h\"\n" << std::endl;
    m_implFs << "using namespace flowbuf;\n\n";

    m_headFs << "#ifndef " << m_includeMacro << std::endl;
    m_headFs << "#define " << m_includeMacro << std::endl;
    m_headFs << std::endl;
    m_headFs << "#include <securec.h>" << std::endl;
    m_headFs << "#include <vector>\n#include <map>\n#include <string>\n#include <limits>\n" << std::endl;
    m_headFs << "#include \"flowbuffer.h\"" << std::endl;
    m_headFs << CppCommon::get_fd_includes(fd);
    m_headFs << std::endl;

    m_namespace_info = CppCommon::GetNamespaceInfo(fd.get_package());
    m_headFs << m_namespace_info.namespaceBegin + "\nusing namespace flowbuf;\n"<< std::endl;
    m_implFs << m_namespace_info.namespaceBegin << std::endl;
}

void CppGenerator::generate_class_define(const FileDesc &fd)
{
    for (uint32_t i = 0; i < fd.oneof_count(); i++) {
        auto oneof_desc = fd.lookup_oneof(i);
        m_headFs << "class " + CppCommon::GetRealFullName(oneof_desc->get_fullname()) + ";\n";
    }

    for (uint32_t i = 0; i < fd.message_count(); i++) {
        auto message_desc = fd.lookup_message(i);
        m_headFs << "class " << CppCommon::GetRealFullName(message_desc->get_fullname()) + ";\n";
    }

    m_headFs << "\n";
}

void CppGenerator::generate_enum(const FileDesc &fd)
{
    for (uint32_t i = 0; i < fd.enum_count(); i++) {
        std::shared_ptr<EnumDesc> enums = fd.lookup_enum(i);
        if (enums->field_count() == 0) {
            continue;
        }

        std::string fullname = enums->get_fullname();
        std::string prefix = CppCommon::GetEnumPrefix(fullname);

        std::string real_full_name = CppCommon::GetRealFullName(fullname);
        m_headFs << "enum " << real_full_name << " : int {" << std::endl;

        /* find the MAX,MIN field to generate MAX,MIN define */
        int max_eid = INT32_MIN;
        int min_eid = INT32_MAX;
        std::shared_ptr<EnumFieldDesc> max_field;
        std::shared_ptr<EnumFieldDesc> min_field;

        /* generate enum definition */
        for (uint32_t j = 0; j < enums->field_count(); j++) {
            std::shared_ptr<EnumFieldDesc> enum_field = enums->lookup_field(j);

            m_headFs << "    " << prefix + enum_field->get_name() << " = " << enum_field->get_id() << ",\n";
            if (enum_field->get_id() >= max_eid) {
                max_field = enum_field;
                max_eid = enum_field->get_id();
            }

            if (enum_field->get_id() <= min_eid) {
                min_field = enum_field;
                min_eid = enum_field->get_id();
            }
        }
        m_headFs << "};\n" << std::endl;

        /* generate MAX, MIN definition */
        m_headFs << "constexpr " << real_full_name << " " << real_full_name << "_MIN = " <<
            prefix + min_field->get_name() << ";\n";
        m_headFs << "constexpr " << real_full_name << " " << real_full_name << "_MAX = " <<
            prefix + max_field->get_name() << ";\n";
    }
}

void CppGenerator::generate_oneof(const FileDesc &fd)
{
    for (uint32_t i = 0; i < fd.oneof_count(); i++) {
        std::shared_ptr<FileDesc> file_desc = std::make_shared<FileDesc>(fd);
        CppOneofProcessor processor(file_desc, fd.lookup_oneof(i));
        if (!processor.GenerateCode()) {
            m_err = true;
            return;
        }
        m_headFs << processor.GetHeadCode() << std::endl;
        m_implFs << processor.GetImplCode() << std::endl;
    }
}

void CppGenerator::generate_message(const FileDesc &fd)
{
    for (uint32_t i = 0; i < fd.message_count(); i++) {
        std::shared_ptr<FileDesc> file_desc = std::make_shared<FileDesc>(fd);
        CppMsgProcessor processor(file_desc, fd.lookup_message(i));
        if (!processor.GenerateCode()) {
            m_err = true;
            return;
        }
        m_headFs << processor.GetHeadCode() << std::endl;
        m_implFs << processor.GetImplCode() << std::endl;
    }
}

void CppGenerator::GenerateTail()
{
    m_headFs << m_namespace_info.namespaceEnd;
    m_headFs << "#endif" << " // " << m_includeMacro;
    m_implFs << m_namespace_info.namespaceEnd;
}

bool CppGenerator::generate_onefile(const FileDesc &fd, const std::string &outputPath)
{
    if (!outputPath.empty() && access(outputPath.data(), W_OK) == -1) {
        std::cout << "file path not exist" << std::endl;
        return false;
    }

    if (!open_files(fd, outputPath)) {
        return false;
    }

    m_headFs << CppCommon::GenerateCopyright();
    m_implFs << CppCommon::GenerateCopyright();
    generate_headinfo(fd);
    generate_class_define(fd);
    generate_enum(fd);
    generate_oneof(fd);
    generate_message(fd);
    GenerateTail();

    close_file(m_headFs);
    close_file(m_implFs);

    return !m_err;
}

bool CppGenerator::open_files(const FileDesc &fd, const std::string &outputPath)
{
    std::string headFilePath = outputPath + fd.get_name() + ".fb.h";
    std::string implFilePath = outputPath + fd.get_name() + ".fb.cpp";

    if (!open_file(m_headFs, headFilePath)) {
        return false;
    }

    if (!open_file(m_implFs, implFilePath)) {
        return false;
    }

    return true;
}

}
}