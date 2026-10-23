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

#include "cpp_oneof_processor.h"
#include <string>
#include "flowbuffer.h"

namespace flowbuf {
namespace cpp {

using namespace std;

void CppOneofProcessor::generate_field_offset()
{
    uint32_t field_offset = FLOWBUF_LAYOUT_HEADER_SIZE + sizeof(uint32_t);
    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); ++i) {
        auto field_desc = m_object_desc->lookup_field(i);
        IdlType field_type = field_desc->get_type();
        uint32_t field_size = 0;

        if (field_desc->get_array_size() > 0) {
            field_size = field_desc->get_array_size() * generate_cpptype_size(field_type);
        } else if (is_scalar_type(field_type) || field_type == IDL_TYPE_ENUM || field_type == IDL_TYPE_RAWDATA) {
            field_size = generate_cpptype_size(field_type);
        } else {
            field_size = OBJECT_OFFSET;
        }
        field_desc->set_field_size(to_string(field_size));
        field_desc->set_field_offset(to_string(field_offset));
    }
}

void CppOneofProcessor::generate_self_definition()
{
    m_head_string += "    struct " + m_object_name + "This {\n";
    m_head_string += "        uint32_t _size;\n        handle _self;\n";
    m_head_string += "        uint32_t oneof_control;\n";

    /* member defined as union */
    m_head_string += "        union {\n";
    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); i++) {
        auto field_desc = m_object_desc->lookup_field(i);
        IdlType field_type = field_desc->get_type();
        string field_name = get_lower_fieldname(field_desc);

        if (field_desc->get_array_size() > 0) {
            m_head_string += "            " + generate_cpptype_string(field_type) +
                             " m_" + field_name + "[" + to_string(field_desc->get_array_size()) + "];\n";
        } else if (is_scalar_type(field_type)) {
            m_head_string += "            " + generate_cpptype_string(field_type) +
                             " m_" + field_name + ";\n";
        } else if (field_type == IDL_TYPE_ENUM) {
            m_head_string += "            " + CppCommon::get_variable_type(field_desc) +
                             " m_" + field_name + ";\n";
        } else if (field_type == IDL_TYPE_RAWDATA) {
            m_head_string += "            RawData m_" + field_name + ";\n";
        } else {
            m_head_string += "            handle m_" + field_name + ";\n";
        }
    }
    m_head_string += "        }u;\n";
    m_head_string += "    } __attribute__((packed)) m_this;\n\n";
    generate_check_field_function();
    m_head_string += R"(
    void set_oneof_control_flag(uint32_t flag) {
        m_this.oneof_control = flag;
    }

)";
    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); i++) {
        auto field_desc = m_object_desc->lookup_field(i);
        string field_name = get_lower_fieldname(field_desc);

        m_head_string += "    void set_has_" + field_name + "() {\n" +
                         "        set_oneof_control_flag(k" + m_object_name + "_" + field_name + ");\n" +
                         "    }\n\n";
    }

    m_head_string += "};\n\n";
}

void CppOneofProcessor::generate_oneof_field_enum_definition()
{
    m_head_string += "    /* oneof control region start */\n";
    m_head_string += "    enum k_" + m_object_name + "Case {\n";

    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); i++) {
        auto field_desc = m_object_desc->lookup_field(i);
        string field_name = get_lower_fieldname(field_desc);

        m_head_string += "         k" + m_object_name + "_" + field_name + " = " + to_string(i + 1) + ",\n";
    }
    m_head_string += "         k" + m_object_name + "_NOT_SET = 0\n";
    m_head_string += "    };\n";
}

void CppOneofProcessor::generate_oneof_field_control_func()
{
    string dst = "&m_this.u";
    string len = "sizeof(m_this.u)";

    m_head_string += "    uint32_t oneof_control_flag() const;\n";
    m_impl_string += "uint32_t " + m_object_name + "::oneof_control_flag() const\n" +
                     "{\n" +
                     "    return m_this.oneof_control;\n" +
                     "}\n\n";

    m_head_string += "    void clear_" + m_object_name + "();\n";
    m_impl_string += "void " + m_object_name + "::clear_" + m_object_name + "()\n" +
                     "{\n" +
                     CppCommon::generate_memset_code(4, dst, len, "0", len, "") +
                     "    m_this.oneof_control = 0;\n"
                     "}\n\n";

    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); i++) {
        auto field_desc = m_object_desc->lookup_field(i);
        string field_name = get_lower_fieldname(field_desc);

        m_head_string += "    bool has_" + field_name + "() const;\n";
        m_impl_string += "bool " + m_object_name + "::has_" + field_name + "() const\n" +
                         "{\n" +
                         "    return oneof_control_flag() == k" + m_object_name + "_" + field_name + ";\n" +
                         "}\n";
    }

    m_head_string += "    /* oneof control region end */\n\n";
}

void CppOneofProcessor::generate_field_function()
{
    generate_oneof_field_enum_definition();
    generate_oneof_field_control_func();

    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); i++) {
        auto field_desc = m_object_desc->lookup_field(i);
        if (field_desc->get_array_size() > 0) {
            generate_array_code(field_desc);
        } else {
            generate_single_code(field_desc);
        }
    }

    generate_helper_code();
}

void CppOneofProcessor::generate_rawdata_serialize()
{
    m_head_string += "    bool serialize_raw(struct FlowbufSglDynamic *sgl, uint32_t &index, uint32_t &offset);\n";
    m_impl_string += "bool " + CppCommon::get_real_full_name(m_object_desc->get_fullname()) +
        "::serialize_raw(struct FlowbufSglDynamic *sgl, uint32_t &index, uint32_t &offset)\n{\n";

    for (uint32_t i = 0; i < m_object_desc->field_count(); ++i) {
        auto field_desc = m_object_desc->lookup_field(i);
        auto type = field_desc->get_type();
        string field_name = get_lower_fieldname(field_desc);
        string variable_type = CppCommon::get_variable_type(field_desc);

        if (type == IDL_TYPE_RAWDATA) {
            m_impl_string += "    if (has_" + field_name +"() && m_this.u.m_" + field_name + ".len > 0 && " +
                "!serialize_rawdata(*sgl, index++, m_this.u.m_" + field_name + ", offset)) {\n" +
                "        return false;\n" +
                "    }\n";
        } else if (type == IDL_TYPE_MESSAGE) {
            std::shared_ptr<MessageDesc> msg_desc = m_file->lookup_message(field_desc->is_import(),
                field_desc->get_defined_filename(), field_desc->get_definedname());
            if (msg_desc != nullptr && msg_desc->has_raw()) {
                m_impl_string += "    if (has_" + field_name + "() && " +
                    "!this->calc_addr<" + variable_type + " *>(this->m_this.u.m_" + field_name +
                    ")->serialize_raw(sgl, index, offset)) {\n" +
                    "        return false;\n" +
                    "    }\n";
            }
        }
    }
    m_impl_string += "    return true;\n}\n\n";
}

void CppOneofProcessor::generate_rawdata_deserialize()
{
    m_head_string +=
        "    bool deserialize_raw(FlowbufSglDynamic const& sgl, uint32_t& index, uint64_t& used_sge_size);\n\n";

    m_impl_string += "bool " + CppCommon::get_real_full_name(m_object_desc->get_fullname()) +
    "::deserialize_raw(FlowbufSglDynamic const& sgl, uint32_t& index, uint64_t& used_sge_size)\n{\n";

    for (uint32_t i = 0; i < m_object_desc->field_count(); ++i) {
        auto field_desc = m_object_desc->lookup_field(i);
        auto type = field_desc->get_type();
        string field_name = get_lower_fieldname(field_desc);
        string variable_type = CppCommon::get_variable_type(field_desc);

        if (type == IDL_TYPE_RAWDATA) {
            m_impl_string += "    if (has_" + field_name +"() && this->m_this.u.m_" + field_name+ ".len > 0) {\n" +
                "        if (used_sge_size == sgl.sge[index].length) {\n" +
                "            ++index;\n" +
                "            used_sge_size = 0;\n" +
                "            if (index >= sgl.sge_num) {\n" +
                "                return false;\n" +
                "            }\n" +
                "        }\n" +
                "        if (!deserialize_single_raw(sgl, index, this->m_this.u.m_" +
                field_name +", used_sge_size)) {\n" +
                "            return false;\n" +
                "        }\n" +
                "        return true;\n" +
                "    }\n";
        } else if (type == IDL_TYPE_MESSAGE) {
            std::shared_ptr<MessageDesc> msg_desc = m_file->lookup_message(field_desc->is_import(),
                field_desc->get_defined_filename(), field_desc->get_definedname());
            if (msg_desc->has_raw()) {
                m_impl_string += "    if (has_" + field_name +"() && !this->calc_addr<" + variable_type +
                    " *>(this->m_this.u.m_" + field_name + ")->deserialize_raw(sgl, index, used_sge_size)) {\n" +
                    "        return false;\n" + "    }\n";
            }
        }
    }

    m_impl_string += "    return true;\n}\n\n";
}

string CppOneofProcessor::generate_oneof_setting_template(const string& field_name) const
{
    return "    if (!has_" + field_name + "()) {\n" +
           "        clear_" + m_object_name + "();\n" +
           "        set_has_" + field_name + "();\n" +
           "    }\n";
}

string CppOneofProcessor::generate_oneof_getting_template(const std::shared_ptr<const FieldDesc>& field_desc,
    const string& field_name, const string& ret_str) const
{
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();

    return string() + "    uint32_t buffer_size = flowbuffer_size();\n" +
           "    if (!has_" + field_name + "() || is_field_overflow(" + field_offset +
           ", " + field_size + ", buffer_size)) {\n" +
           "        return " + ret_str + ";\n" +
           "    }\n";
}

void CppOneofProcessor::generate_static_function()
{
    m_head_string += "class " + m_object_name + " {\npublic:\n";
    m_head_string += "    static " + m_object_name + " *create(Flowbuffer *fb);\n";
    m_impl_string += m_object_name + " *" + m_object_name + "::create(Flowbuffer *fb)\n" +
                     "{\n" +
                     "    struct " + m_object_name + "This *rst = (struct " + m_object_name + "This"
                     " *)fb->fb_alloc(sizeof(m_this));\n" +
                     "    if (rst == nullptr) {\n" +
                     "        return nullptr;\n" +
                     "    }\n" +
                     "    rst->_size = sizeof(m_this);\n" +
                     "    rst->_self = fb->calc_offset((uint8_t*)rst);\n" +
                     "    return (" + m_object_name + " *)rst;\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_raw_release_function()
{
    if (!m_object_desc->has_raw()) {
        return;
    }

    m_head_string += "    void check_and_release_raw(uint64_t& freed_addr);\n";
    m_impl_string += "void " + m_object_name + "::check_and_release_raw(uint64_t& freed_addr)\n" +
        "{\n";

    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); ++i) {
        auto field_desc = m_object_desc->lookup_field(i);
        generate_single_raw_release_function(field_desc);
    }

    m_impl_string += "}\n";
}

void CppOneofProcessor::generate_single_raw_release_function(const std::shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    auto type = field_desc->get_type();
    if (type == IDL_TYPE_RAWDATA) {
        m_impl_string += "    auto _" + field_name + " = " + field_name + "();\n" +
            "    release_raw(_" + field_name + ", freed_addr);\n";
    } else if (type == IDL_TYPE_MESSAGE) {
        std::shared_ptr<MessageDesc> msg_desc = m_file->lookup_message(field_desc->is_import(),
            field_desc->get_defined_filename(), field_desc->get_definedname());
        if (msg_desc->has_raw()) {
            generate_single_nested_raw_release(field_name);
        }
    } else if (type == IDL_TYPE_UNION) {
        std::shared_ptr<OneofDesc> oneof_desc = m_file->lookup_oneof(field_desc->is_import(),
            field_desc->get_defined_filename(), field_desc->get_definedname());
        if (oneof_desc->has_raw()) {
            generate_single_nested_raw_release(field_name);
        }
    }
}

void CppOneofProcessor::generate_scalar_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    IdlType field_type = field_desc->get_type();

    m_head_string += generate_deprecated_attribute(field_desc) +
                     "bool set_" + field_name + "(" +
                     generate_cpptype_string(field_type) + " value);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name + "(" +
                     generate_cpptype_string(field_type) + " value)\n" +
                     "{\n" +
                     generate_oneof_setting_template(field_name) +
                     "    m_this.u.m_" + field_name + " = value;\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_string_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) +
                     "bool set_" + field_name + "_from_msg(const char *value);\n";
    m_head_string += generate_deprecated_attribute(field_desc) +
                     "bool set_" + field_name + "_handle(const handle value);\n";

    m_impl_string += "bool " + m_object_name + "::set_" + field_name + "_from_msg(const char *value)\n" +
                     "{\n" +
                     "    if (value == nullptr) {\n" +
                     "        return true;\n" +
                     "    }\n" +
                     generate_oneof_setting_template(field_name) +
                     "    m_this.u.m_" + field_name + " = ((uint8_t *)value - get_base_addr() - OBJECT_OFFSET);\n" +
                     "    return true;\n" +
                     "}\n\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name + "_handle(const handle value)\n" +
                     "{\n" +
                     generate_oneof_setting_template(field_name) +
                     "    m_this.u.m_" + field_name + " = value;\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_bytes_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) +
                     "bool set_" + field_name + "_from_msg(const uint8_t *content);\n";
    m_head_string += generate_deprecated_attribute(field_desc) +
                     "bool set_" + field_name + "_handle(const handle value);\n";

    m_impl_string += "bool " + m_object_name + "::set_" + field_name + "_from_msg(const uint8_t *content)\n" +
                     "{\n" +
                     "    if (content == nullptr) {\n" +
                     "        return true;\n" +
                     "    }\n" +
                     generate_oneof_setting_template(field_name) +
                     "    m_this.u.m_" + field_name + " = (content - get_base_addr() - OBJECT_OFFSET);\n" +
                     "    return true;\n" +
                     "}\n\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name + "_handle (const handle value)\n" +
                     "{\n" +
                     generate_oneof_setting_template(field_name) +
                     "    m_this.u.m_" + field_name + " = value;\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_enum_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string variable_type = CppCommon::get_variable_type(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) +
                     "bool set_" + field_name + "(" + variable_type + " value);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name + "(" + variable_type + " value)\n" +
                     "{\n" +
                     generate_oneof_setting_template(field_name) +
                     "    m_this.u.m_" + field_name + " = value;\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_array_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string array_size = to_string(field_desc->get_array_size());
    IdlType field_type = field_desc->get_type();

    m_head_string += generate_deprecated_attribute(field_desc) +
                     "bool set_" + field_name + "(uint32_t idx, " +
                     generate_cpptype_string(field_type) + " value);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name + "(uint32_t idx, " +
                     generate_cpptype_string(field_type) + " value)" +
                     "{\n" +
                     "    if (idx >= " + array_size + ") {\n" +
                     "        return false;\n" +
                     "    }\n" +
                     generate_oneof_setting_template(field_name) +
                     "    m_this.u.m_" + field_name + "[idx] = value;\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_nested_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string variable_type = CppCommon::get_variable_type(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) +
                     "bool set_" + field_name + "(const " + variable_type +
                     " *" + field_name + ");\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name + "(const " +
                     variable_type + " *" + field_name + ")\n" +
                     "{\n" +
                     "    if (" + field_name + " == nullptr) {\n" +
                     "        m_this.u.m_" + field_name + " = 0;\n" +
                     "        return true;\n" +
                     "    }\n" +
                     generate_oneof_setting_template(field_name) +
                     "    m_this.u.m_" + field_name + " = " + field_name + "->get_self();\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_oneof_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    this->generate_nested_set_code(field_desc);
}

void CppOneofProcessor::generate_rawdata_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) +
        "bool set_" + field_name + "(const Raw &_raw);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name + "(const Raw &_raw)\n"
        "{\n" +
        generate_oneof_setting_template(field_name) +
        "    RawData *_rawdata = &m_this.u.m_" + field_name + ";\n" +
        "    if (_raw.ptr == 0 || _raw.len == 0) {\n" +
        "        _rawdata->len = 0;\n" +
        "        _rawdata->ptr = 0;\n" +
        "    } else {\n" +
        "        _rawdata->ptr = _raw.ptr;\n" +
        "        _rawdata->len = _raw.len;\n" +
        "    }\n" +
        "    _rawdata->flag = 0;\n" +
        "    _rawdata->is_reserved = _raw.is_reserved;\n" +
        "    _rawdata->is_rendezvoused = _raw.is_rendezvoused;\n" +
        "    return true;\n" +
        "}\n\n";
}

void CppOneofProcessor::generate_scalar_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    IdlType field_type = field_desc->get_type();

    m_head_string += generate_deprecated_attribute(field_desc) + generate_cpptype_string(field_type) +
                     " " + field_name + "() const;\n";
    m_impl_string += generate_cpptype_string(field_type) +
        " " + m_object_name + "::" + field_name + "() const\n" +
        "{\n" +
        generate_oneof_getting_template(field_desc, field_name, "0") +
        "    return m_this.u.m_" + field_name + ";\n" +
        "}\n" +
        "\n";
}

void CppOneofProcessor::generate_string_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) +
                     "std::string " + field_name + "() const;\n";
    m_head_string += generate_deprecated_attribute(field_desc) +
                     "const char *chars_" + field_name + "() const;\n";
    m_head_string += generate_deprecated_attribute(field_desc) +
                     "handle " + field_name + "_handle() const;\n";

    m_impl_string += "std::string " + m_object_name + "::" + field_name + "() const\n" +
                     "{\n" +
                     generate_oneof_getting_template(field_desc, field_name, "std::string(\"\")") +
                     "    if (m_this.u.m_" + field_name +" == 0 || is_handle_overflow(m_this.u.m_" + field_name +
                     ", OBJECT_OFFSET, buffer_size) || " + "is_string_overflow(m_this.u.m_" +
                     field_name +", buffer_size)) {\n" +
                     "        return \"\";\n" +
                     "    }\n" +
                     "    uint8_t *str_addr = (uint8_t *)(get_base_addr() + this->m_this.u.m_" +
                     field_name + " + OBJECT_OFFSET);\n" +
                     "    uint32_t str_size = *(uint32_t *)(str_addr - OBJECT_OFFSET);\n" +
                     "    return std::string((char *)str_addr, str_size - 1);\n" +
                     "}\n\n";
    m_impl_string += "const char *" + m_object_name + "::chars_" + field_name + "() const\n" +
                     "{\n" +
                     generate_oneof_getting_template(field_desc, field_name, "nullptr") +
                     "    if (m_this.u.m_" + field_name +" == 0 || is_handle_overflow(m_this.u.m_" + field_name +
                     ", OBJECT_OFFSET, buffer_size) || " + "is_string_overflow(m_this.u.m_" +
                     field_name +", buffer_size)) {\n" +
                     "        return nullptr;\n" +
                     "    }\n" +
                     "    uint8_t *str_addr = (uint8_t *)(get_base_addr() + this->m_this.u.m_" +
                     field_name + " + OBJECT_OFFSET);\n" +
                     "    return (char *)str_addr;\n" +
                     "}\n\n";
    m_impl_string += "handle " + m_object_name + "::" + field_name + "_handle() const\n" +
                     "{\n" +
                     generate_oneof_getting_template(field_desc, field_name, "0") +
                     "    return this->m_this.u.m_" + field_name + ";\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_bytes_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();
    string field_handle = "m_this.u.m_" + field_name;

    m_head_string += generate_deprecated_attribute(field_desc) +
                     "void " + field_name + "(uint8_t *&content, uint32_t &length) const;\n";
    m_head_string += generate_deprecated_attribute(field_desc) +
                     "handle " + field_name + "_handle() const;\n";

    m_impl_string += "void " + m_object_name + "::" + field_name + "(uint8_t *&content, uint32_t &length) const\n" +
                     "{\n" +
                     "    if (!has_" + field_name + "()) {\n" +
                     "        length = 0;\n" +
                     "        content = nullptr;\n" +
                     "        return;\n" +
                     "    }\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_overflow(" + field_offset + ", "+ field_size + ", buffer_size) || " +
                     field_handle +" == 0 ||\n" +
                     "        is_handle_overflow(" + field_handle +", OBJECT_OFFSET, buffer_size) ||\n" +
                     "        is_string_overflow(" + field_handle +", buffer_size)) {\n" +
                     "        content = nullptr;\n" +
                     "        length = 0;\n"
                     "        return;\n" +
                     "    }\n" +
                     "    uint8_t *content_addr = m_this.u.m_" + field_name + " + get_base_addr();\n"
                     "    length = *(uint32_t *)(content_addr);\n" +
                     "    content = (uint8_t *)(content_addr + OBJECT_OFFSET);\n" +
                     "}\n\n";
    m_impl_string += "handle " + m_object_name + "::" + field_name + "_handle() const \n" +
                     "{\n" +
                     generate_oneof_getting_template(field_desc, field_name, "0") +
                     "    return this->m_this.u.m_" + field_name + ";\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_enum_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string variable_type = CppCommon::get_variable_type(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) + variable_type + " " + field_name + "() const;\n";
    m_impl_string += variable_type + " " + m_object_name + "::" + field_name + "() const\n" +
                     "{\n" +
                     generate_oneof_getting_template(field_desc, field_name, variable_type + "_MIN") +
                     "    return m_this.u.m_" + field_name + ";\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_array_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    IdlType field_type = field_desc->get_type();
    string array_size = to_string(field_desc->get_array_size());

    m_head_string += generate_deprecated_attribute(field_desc) + generate_cpptype_string(field_type) +
                     " " + field_name + "(uint32_t idx) const;\n";
    m_impl_string += generate_cpptype_string(field_type) +
        " " + m_object_name + "::" + field_name + "(uint32_t idx) const\n" +
        "{\n" +
        generate_oneof_getting_template(field_desc, field_name, "0") +
        "    if (idx >= " + array_size + ") {\n" +
        "        return 0;\n" +
        "    }\n" +
        "    return m_this.u.m_" + field_name + "[idx];\n" +
        "}\n" +
        "\n";
}

void CppOneofProcessor::generate_nested_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_handle = "m_this.u.m_" + field_name;
    string variable_type = CppCommon::get_variable_type(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) + variable_type + " *" + field_name + "() const;\n";
    m_impl_string += variable_type + " *" + m_object_name + "::" + field_name + "() const\n" +
                     "{\n" +
                     generate_oneof_getting_template(field_desc, field_name, "nullptr") +
                     "    if (" + field_handle + " == 0 || " +
                     "is_handle_overflow(" + field_handle +", FLOWBUF_LAYOUT_HEADER_SIZE, buffer_size) || " +
                     "is_message_invalid(" + field_handle +", buffer_size)) {\n" +
                     "        return nullptr;\n" +
                     "    }\n" +
                     "    return calc_addr<" + variable_type + "*>(" + field_handle + ");\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_oneof_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    generate_nested_get_code(field_desc);
}

void CppOneofProcessor::generate_rawdata_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) + "Raw " + field_name + "();\n";
    m_impl_string += "Raw " + m_object_name + "::" + field_name + "()\n" +
        "{\n" +
        "    Raw _raw;\n" +
        "    if (!has_" + field_name + "()) {\n" +
        "        static Raw zero_raw;\n"
        "        return zero_raw;\n" +
        "    }\n" +
        "    RawData *_rawdata = &m_this.u.m_" + field_name + ";\n" +
        "    if (_rawdata->ptr == 0 || _rawdata->is_serialized == 0) {\n" +
        "        _raw.ptr = _rawdata->ptr;\n" +
        "    } else {\n" +
        "        _raw.ptr = this->calc_addr<uintptr_t>(_rawdata->offset);\n" +
        "    }\n" +
        "    _raw.flag = 0;\n" +
        "    _raw.is_reserved = _rawdata->is_reserved;\n" +
        "    _raw.is_rendezvoused = _rawdata->is_rendezvoused;\n" +
        "    _raw.len = _rawdata->len;\n\n" +
        "    return _raw;\n" +
        "}\n" +
        "\n";
}

}
}
