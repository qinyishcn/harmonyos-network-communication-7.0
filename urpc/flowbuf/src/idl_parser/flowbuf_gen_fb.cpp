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

#include <string>
#include <iostream>
#include <cstdint>
#include <sstream>
#include <unistd.h>
#include <sys/stat.h>
#include <memory>

#include "flowbuf_descriptor.h"
#include "flowbuf_gen_fb.h"

using namespace std;

namespace flowbuf {

void FlowbufGenFb::create_fbs(const std::vector<std::shared_ptr<FileDesc>> filedescs,
                              const std::vector<std::string> &output_path)
{
    for (uint32_t i = 0; i < filedescs.size(); i++) {
        if (!output_path[i].empty() && access(output_path[i].data(), W_OK) == -1) {
            std::cout << "file path not exist" << std::endl;
            return;
        }

        std::string file_path = output_path[i] + filedescs[i]->get_name() + ".fb";
        struct stat st;
        int ret = access(file_path.data(), W_OK);
        if (ret == 0) {
#ifdef _WIN32
            if (stat(file_path.data(), &st) == 0 && !S_ISREG(st.st_mode)) {
#else
            if (lstat(file_path.data(), &st) == 0 && !S_ISREG(st.st_mode)) {
#endif
                std::cout << "Invalid file: " + file_path + ".\n" << std::endl;
                return;
            }
        } else {
            if (errno != ENOENT) {
                return;
            }
        }

        m_fb_fs.open(file_path, std::fstream::in | std::fstream::out | std::fstream::trunc);
        if (!m_fb_fs.is_open()) {
            std::cout << "Failed to open file, file path: " + file_path + ".\n" << std::endl;
            return;
        }

        gen_empty_msg = false;
        generate_headinfo(filedescs[i]);
        if (gen_empty_msg) {
            generate_empty_message();
            gen_empty_msg = false;
        }
        generate_messages(filedescs[i]);
        generate_enums(filedescs[i]);
        generate_oneofs(filedescs[i]);
        generate_services(filedescs[i]);

        m_fb_fs.close();
    }

    std::cout << "*** Field id, option, extend, extensions and reserved statements may be skipped. ***" << std::endl;
    std::cout << "*** Please confirm these statements. ***" << std::endl;
    return;
}

std::string FlowbufGenFb::splice_fullname(const std::string &package_name,
                                          const std::string &defined_name,
                                          bool is_import) const
{
    std::string res;
    if (!is_import || package_name.empty()) {
        res = defined_name;
    } else {
        res = std::string('.' + package_name + '.' + defined_name);
    }
    return res;
}

void FlowbufGenFb::generate_import(const std::shared_ptr<const FileDesc> fd)
{
    if (fd->has_import()) {
        auto import_name_map = fd->get_import_map();
        for (std::map<std::string, ImportInfo>::const_iterator it = import_name_map.cbegin();
             it != import_name_map.cend(); ++it) {
            if (it->second.m_is_weak) {
                continue;
            }

            std::string name = it->second.m_enter_name;
            std::string appendix = ".proto";
            name = name.substr(0, name.length() - appendix.length());
            (void)name.append(".fb");
            if (!it->second.m_comment_front.empty()) {
                m_fb_fs << it->second.m_comment_front;
            }
            m_fb_fs << "import \"" + name + "\";";
            if (!it->second.m_comment_end.empty()) {
                m_fb_fs << "    " << it->second.m_comment_end;
            }
            m_fb_fs << std::endl;
        }
        m_fb_fs << std::endl;
    }
}

void FlowbufGenFb::generate_headinfo(const std::shared_ptr<const FileDesc> fd)
{
    m_fb_fs << "// Generated from " + fd->get_name() + ".proto\n" << std::endl;
    if (!fd->get_syntax_comment_front().empty()) {
        m_fb_fs << fd->get_syntax_comment_front();
    }
    m_fb_fs << "syntax =  \"flowbuf1\";";
    if (!fd->get_syntax_comment_end().empty()) {
        m_fb_fs << "    " << fd->get_syntax_comment_end();
    }
    m_fb_fs << "\n" << std::endl;

    generate_import(fd);

    if (!fd->get_package().empty()) {
        if (!fd->get_package_comment_front().empty()) {
            m_fb_fs << fd->get_package_comment_front();
        }
        m_fb_fs << "package " + fd->get_package() + ";";
        if (!fd->get_package_comment_end().empty()) {
            m_fb_fs << "    " << fd->get_package_comment_end();
        }
        m_fb_fs << "\n" << std::endl;
    }
}

void FlowbufGenFb::generate_empty_message()
{
    m_fb_fs << "message Empty {" << std::endl;
    m_fb_fs << "}\n" << std::endl;
}

void FlowbufGenFb::generate_one_enum(const std::shared_ptr<EnumDesc> enumdesc, int level)
{
    if (level == 0 && enumdesc->get_fullname().find('.') != string::npos) {
        return;
    }

    std::string space = "";
    for (int i = 0; i < level; i++) {
        (void)space.append("    ");
    }

    if (!enumdesc->get_comment_front().empty()) {
        m_fb_fs << space + enumdesc->get_comment_front();
    }
    m_fb_fs << space + "enum " + enumdesc->get_name() + " {";
    if (!enumdesc->get_comment_end().empty()) {
        m_fb_fs << "    " << enumdesc->get_comment_end();
    }
    m_fb_fs << std::endl;

    auto field_count = enumdesc->field_count();
    std::string field_str;
    for (uint32_t j = 0; j < field_count; j++) {
        field_str = "";
        std::shared_ptr<EnumFieldDesc>field = enumdesc->lookup_field(j);
        if (!field->get_comment_front().empty()) {
            field_str += space + "    " + field->get_comment_front();
        }
        field_str += space + "    ";
        (void)field_str.append(field->get_name());
        (void)field_str.append(" = " + to_string(field->get_id()));
        if (field->is_deprecated()) {
            (void)field_str.append(" [deprecated = true]");
        }

        (void)field_str.append(";");
        if (!field->get_comment_end().empty()) {
            field_str += "    " + field->get_comment_end();
        }
        m_fb_fs << field_str << std::endl;
    }
    m_fb_fs << space + "}" << std::endl;
    if (level == 0) {
        m_fb_fs << std::endl;
    }
}

void FlowbufGenFb::generate_enums(const std::shared_ptr<const FileDesc> fd)
{
    auto enum_size = fd->enum_count();
    int level = 0;
    for (uint32_t i = 0; i < enum_size; i++) {
        std::shared_ptr<EnumDesc> enumDesc = fd->lookup_enum(i);
        generate_one_enum(enumDesc, level);
    }
}

void FlowbufGenFb::generate_one_oneof(const std::shared_ptr<OneofDesc> oneof, int level)
{
    if (level == 0 && oneof->get_fullname().find('.') != string::npos) {
        return;
    }

    std::string space = "";
    for (int i = 0; i < level; i++) {
        (void)space.append("    ");
    }
    if (!oneof->get_comment_front().empty()) {
        m_fb_fs << space + oneof->get_comment_front();
    }
    m_fb_fs << space + "oneof " + oneof->get_name() + " {";
    if (!oneof->get_comment_end().empty()) {
        m_fb_fs << "    " << oneof->get_comment_end();
    }
    m_fb_fs << std::endl;

    auto field_count = oneof->field_count();
    std::string field_str;
    for (uint32_t j = 0; j < field_count; j++) {
        field_str = "";
        std::shared_ptr<FieldDesc>field = oneof->lookup_field(j);
        if (!field->get_comment_front().empty()) {
            field_str += space + "    " + field->get_comment_front();
        }
        field_str += space + "    ";
        std::string definedtype = splice_fullname(field->get_defined_package(),
                                                  field->get_definedname(),
                                                  field->is_import());
        (void)field_str.append(definedtype + " ");
        (void)field_str.append(field->get_name());
        if (field->get_array_size() != 0) {
            (void)field_str.append("[" + to_string(field->get_array_size()) + "] ");
        }
        if (field->is_deprecated()) {
            (void)field_str.append(" [deprecated = true]");
        }

        (void)field_str.append(";");
        if (!field->get_comment_end().empty()) {
            field_str += "    " + field->get_comment_end();
        }
        m_fb_fs << field_str << std::endl;
    }
    m_fb_fs << space + "}" << std::endl;
    if (level == 0) {
        m_fb_fs << std::endl;
    }
}

void FlowbufGenFb::generate_oneofs(const std::shared_ptr<const FileDesc> fd)
{
    auto oneof_size = fd->oneof_count();
    int level = 0;
    for (uint32_t i = 0; i < oneof_size; i++) {
        std::shared_ptr<OneofDesc> oneof = fd->lookup_oneof(i);
        generate_one_oneof(oneof, level);
    }
}

void FlowbufGenFb::generate_one_field(const std::shared_ptr<FieldDesc> field, const std::string &space)
{
    if (!field->get_comment_front().empty()) {
        m_fb_fs << space << "    " << field->get_comment_front();
    }
    m_fb_fs << space << "    ";
    if (field->is_repeated()) {
        m_fb_fs << "repeated ";
    }

    if (field->get_type() == flowbuf::IdlType::IDL_TYPE_MAP) {
        std::string definedtype = splice_fullname(field->get_submap_desc()->get_defined_package(),
                                                  field->get_submap_desc()->get_value_typename().m_name,
                                                  field->get_submap_desc()->is_import());
        m_fb_fs << "map<" << field->get_submap_desc()->get_key_typename().m_name <<
                        ", " << definedtype << "> ";
    } else {
        std::string definedtype = splice_fullname(field->get_defined_package(),
                                                  field->get_definedname(),
                                                  field->is_import());
        m_fb_fs << definedtype << " ";
    }

    m_fb_fs << field->get_name();
    if (field->get_array_size() != 0) {
        m_fb_fs << "[" << to_string(field->get_array_size()) << "] ";
    }

    if (field->has_default()) {
        if (field->get_type() == flowbuf::IDL_TYPE_STRING) {
            m_fb_fs << " [default = \"" << field->get_default_value() << "\"]";
        } else {
            m_fb_fs << " [default = " << field->get_default_value() << "]";
        }
    }

    if (field->is_deprecated()) {
        m_fb_fs << " [deprecated = true]";
    }
    if (field->get_comment_end().empty()) {
        m_fb_fs << ";" << std::endl;
    } else {
        m_fb_fs << ";" << "    " << field->get_comment_end() << std::endl;
    }
}

void FlowbufGenFb::generate_one_message(const std::shared_ptr<MessageDesc> message, int level)
{
    if (level == 0 && message->get_fullname().find('.') != string::npos) {
        return;
    }

    std::string space = "";
    for (int i = 0; i < level; i++) {
        (void)space.append("    ");
    }

    if (!message->get_comment_front().empty()) {
        m_fb_fs << space + message->get_comment_front();
    }
    m_fb_fs << space + "message " + message->get_name() + " {";
    if (!message->get_comment_end().empty()) {
        m_fb_fs << "    " << message->get_comment_end();
    }
    m_fb_fs << std::endl;

    auto nested_message_count = message->nested_message_count();
    for (uint32_t j = 0; j < nested_message_count; j++) {
        std::shared_ptr<flowbuf::MessageDesc>nested_message = message->lookup_nested_message(j);
        generate_one_message(nested_message, level + 1);
    }

    auto nested_enum_count = message->nested_enum_count();
    for (uint32_t j = 0; j < nested_enum_count; j++) {
        std::shared_ptr<flowbuf::EnumDesc>nested_enum = message->lookup_nested_enum(j);
        generate_one_enum(nested_enum, level + 1);
    }

    auto nested_oneof_count = message->nested_oneof_count();
    for (uint32_t j = 0; j < nested_oneof_count; j++) {
        std::shared_ptr<flowbuf::OneofDesc>nested_oneof = message->lookup_nested_oneof(j);
        generate_one_oneof(nested_oneof, level + 1);
    }

    auto field_count = message->field_count();
    for (uint32_t j = 0; j < field_count; j++) {
        std::shared_ptr<flowbuf::FieldDesc>field = message->lookup_field(j);
        generate_one_field(field, space);
    }
    m_fb_fs << space << "}" << std::endl;
    if (level == 0) {
        m_fb_fs << std::endl;
    }
}

void FlowbufGenFb::generate_messages(const std::shared_ptr<const FileDesc> fd)
{
    auto message_size = fd->message_count();
    int level = 0;
    for (uint32_t i = 0; i < message_size; i++) {
        std::shared_ptr<flowbuf::MessageDesc> message = fd->lookup_message(i);
        generate_one_message(message, level);
    }
}

void FlowbufGenFb::generate_one_service(const std::shared_ptr<ServiceDesc> service)
{
    if (!service->get_comment_front().empty()) {
        m_fb_fs << service->get_comment_front();
    }
    m_fb_fs << "service " + service->get_name() + " {";
    if (!service->get_comment_end().empty()) {
        m_fb_fs << "    " << service->get_comment_end();
    }
    m_fb_fs << std::endl;

    auto method_size = service->method_count();
    for (uint32_t i = 0; i < method_size; i++) {
        std::shared_ptr<MethodDesc> method = service->lookup_method(i);
        if (!method->get_comment_front().empty()) {
            m_fb_fs << "    " << method->get_comment_front();
        }
        std::string requesttype = splice_fullname(method->get_package(MethodDesc::TYPE_REQUEST),
                                                  method->get_field_name(MethodDesc::TYPE_REQUEST),
                                                  method->is_import(MethodDesc::TYPE_REQUEST));
        std::string replytype = splice_fullname(method->get_package(MethodDesc::TYPE_REPLY),
                                                method->get_field_name(MethodDesc::TYPE_REPLY),
                                                method->is_import(MethodDesc::TYPE_REPLY));
        m_fb_fs << "    rpc " << method->get_name() << " (";
        if (method->is_stream(MethodDesc::TYPE_REQUEST)) {
            m_fb_fs << "stream ";
        }
        m_fb_fs << requesttype << ") returns (";
        if (method->is_stream(MethodDesc::TYPE_REPLY)) {
            m_fb_fs << "stream ";
        }
        m_fb_fs << replytype << ");";
        if (!method->get_comment_end().empty()) {
            m_fb_fs << "    " << method->get_comment_end();
        }
        m_fb_fs << std::endl;
    }
    m_fb_fs << "}\n" << std::endl;
}

void FlowbufGenFb::generate_services(const std::shared_ptr<const FileDesc> fd)
{
    auto service_size = fd->service_count();
    for (uint32_t i = 0; i < service_size; i++) {
        std::shared_ptr<ServiceDesc> service = fd->lookup_service(i);
        generate_one_service(service);
    }
}
}
