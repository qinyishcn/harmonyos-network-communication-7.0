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

constexpr int INDENT_L1 = 4;

void CppOneofProcessor::GenerateFieldOffset()
{
    uint32_t fieldOffset = FLOWBUF_LAYOUT_HEADER_SIZE + sizeof(uint32_t);
    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); ++i) {
        auto field_desc = m_object_desc->lookup_field(i);
        IdlType field_type = field_desc->get_type();
        uint32_t fieldSize = 0;

        if (field_desc->get_array_size() > 0) {
            fieldSize = field_desc->get_array_size() * generate_cpptype_size(field_type);
        } else if (is_scalar_type(field_type) || field_type == IDL_TYPE_ENUM || field_type == IDL_TYPE_RAWDATA) {
            fieldSize = generate_cpptype_size(field_type);
        } else {
            fieldSize = OBJECT_OFFSET;
        }
        field_desc->set_field_size(to_string(fieldSize));
        field_desc->set_field_offset(to_string(fieldOffset));
    }
}

void CppOneofProcessor::GenerateSelfDefinition()
{
    m_headString += "    struct " + m_object_name + "This {\n";
    m_headString += "        uint32_t _size;\n        handle _self;\n";
    m_headString += "        uint32_t oneof_control;\n";

    /* member defined as union */
    m_headString += "        union {\n";
    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); i++) {
        auto field_desc = m_object_desc->lookup_field(i);
        IdlType field_type = field_desc->get_type();
        string fieldName = get_lower_fieldname(field_desc);

        if (field_desc->get_array_size() > 0) {
            m_headString += "            " + generate_cpptype_string(field_type) +
                             " m_" + fieldName + "[" + to_string(field_desc->get_array_size()) + "];\n";
        } else if (is_scalar_type(field_type)) {
            m_headString += "            " + generate_cpptype_string(field_type) +
                             " m_" + fieldName + ";\n";
        } else if (field_type == IDL_TYPE_ENUM) {
            m_headString += "            " + CppCommon::get_variable_type(field_desc) +
                             " m_" + fieldName + ";\n";
        } else if (field_type == IDL_TYPE_RAWDATA) {
            m_headString += "            RawData m_" + fieldName + ";\n";
        } else {
            m_headString += "            handle m_" + fieldName + ";\n";
        }
    }
    m_headString += "        }u;\n";
    m_headString += "    } __attribute__((packed)) m_this;\n\n";
    GenerateCheckFieldFunction();
    m_headString += R"(
    void set_oneof_control_flag(uint32_t flag) {
        m_this.oneof_control = flag;
    }

)";
    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); i++) {
        auto field_desc = m_object_desc->lookup_field(i);
        string fieldName = get_lower_fieldname(field_desc);

        m_headString += "    void set_has_" + fieldName + "() {\n" +
                         "        set_oneof_control_flag(k" + m_object_name + "_" + fieldName + ");\n" +
                         "    }\n\n";
    }

    m_headString += "};\n\n";
}

void CppOneofProcessor::GenerateOneofFieldEnumDefinition()
{
    m_headString += "    /* oneof control region start */\n";
    m_headString += "    enum k_" + m_object_name + "Case {\n";

    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); i++) {
        auto field_desc = m_object_desc->lookup_field(i);
        string fieldName = get_lower_fieldname(field_desc);

        m_headString += "         k" + m_object_name + "_" + fieldName + " = " + to_string(i + 1) + ",\n";
    }
    m_headString += "         k" + m_object_name + "_NOT_SET = 0\n";
    m_headString += "    };\n";
}

void CppOneofProcessor::GenerateOneofFieldControlFunc()
{
    string dst = "&m_this.u";
    string len = "sizeof(m_this.u)";

    m_headString += "    uint32_t oneof_control_flag() const;\n";
    m_implString += "uint32_t " + m_object_name + "::oneof_control_flag() const\n" +
                     "{\n" +
                     "    return m_this.oneof_control;\n" +
                     "}\n\n";

    m_headString += "    void clear_" + m_object_name + "();\n";
    m_implString += "void " + m_object_name + "::clear_" + m_object_name + "()\n" +
                     "{\n" +
                     CppCommon::GenerateMemsetCode(INDENT_L1, dst, len, "0", len, "") +
                     "    m_this.oneof_control = 0;\n"
                     "}\n\n";

    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); i++) {
        auto field_desc = m_object_desc->lookup_field(i);
        string fieldName = get_lower_fieldname(field_desc);

        m_headString += "    bool has_" + fieldName + "() const;\n";
        m_implString += "bool " + m_object_name + "::has_" + fieldName + "() const\n" +
                         "{\n" +
                         "    return oneof_control_flag() == k" + m_object_name + "_" + fieldName + ";\n" +
                         "}\n";
    }

    m_headString += "    /* oneof control region end */\n\n";
}

void CppOneofProcessor::GenerateFieldFunction()
{
    GenerateOneofFieldEnumDefinition();
    GenerateOneofFieldControlFunc();

    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); i++) {
        auto field_desc = m_object_desc->lookup_field(i);
        if (field_desc->get_array_size() > 0) {
            generate_array_code(field_desc);
        } else {
            generate_single_code(field_desc);
        }
    }

    GenerateHelperCode();
}

void CppOneofProcessor::GenerateRawdataSerialize()
{
    m_headString += "    bool serialize_raw(struct FlowbufSglDynamic *sgl, uint32_t &index, uint32_t &offset);\n";
    m_implString += "bool " + CppCommon::GetRealFullName(m_object_desc->get_fullname()) +
        "::serialize_raw(struct FlowbufSglDynamic *sgl, uint32_t &index, uint32_t &offset)\n{\n";

    for (uint32_t i = 0; i < m_object_desc->field_count(); ++i) {
        auto field_desc = m_object_desc->lookup_field(i);
        auto type = field_desc->get_type();
        string fieldName = get_lower_fieldname(field_desc);
        string variableType = CppCommon::get_variable_type(field_desc);

        if (type == IDL_TYPE_RAWDATA) {
            m_implString += "    if (has_" + fieldName +"() && m_this.u.m_" + fieldName + ".len > 0 && " +
                "!serialize_rawdata(*sgl, index++, m_this.u.m_" + fieldName + ", offset)) {\n" +
                "        return false;\n" +
                "    }\n";
        } else if (type == IDL_TYPE_MESSAGE) {
            std::shared_ptr<MessageDesc> msg_desc = m_file->lookup_message(field_desc->is_import(),
                field_desc->get_defined_filename(), field_desc->get_definedname());
            if (msg_desc != nullptr && msg_desc->has_raw()) {
                m_implString += "    if (has_" + fieldName + "() && " +
                    "!this->calc_addr<" + variableType + " *>(this->m_this.u.m_" + fieldName +
                    ")->serialize_raw(sgl, index, offset)) {\n" +
                    "        return false;\n" +
                    "    }\n";
            }
        }
    }
    m_implString += "    return true;\n}\n\n";
}

void CppOneofProcessor::GenerateRawdataDeserialize()
{
    m_headString +=
        "    bool deserialize_raw(FlowbufSglDynamic const& sgl, uint32_t& index, uint64_t& used_sge_size);\n\n";

    m_implString += "bool " + CppCommon::GetRealFullName(m_object_desc->get_fullname()) +
    "::deserialize_raw(FlowbufSglDynamic const& sgl, uint32_t& index, uint64_t& used_sge_size)\n{\n";

    for (uint32_t i = 0; i < m_object_desc->field_count(); ++i) {
        auto field_desc = m_object_desc->lookup_field(i);
        auto type = field_desc->get_type();
        string fieldName = get_lower_fieldname(field_desc);
        string variableType = CppCommon::get_variable_type(field_desc);

        if (type == IDL_TYPE_RAWDATA) {
            m_implString += "    if (has_" + fieldName +"() && this->m_this.u.m_" + fieldName+ ".len > 0) {\n" +
                "        if (used_sge_size == sgl.sge[index].length) {\n" +
                "            ++index;\n" +
                "            used_sge_size = 0;\n" +
                "            if (index >= sgl.sge_num) {\n" +
                "                return false;\n" +
                "            }\n" +
                "        }\n" +
                "        if (!deserialize_single_raw(sgl, index, this->m_this.u.m_" +
                fieldName +", used_sge_size)) {\n" +
                "            return false;\n" +
                "        }\n" +
                "        return true;\n" +
                "    }\n";
        } else if (type == IDL_TYPE_MESSAGE) {
            std::shared_ptr<MessageDesc> msg_desc = m_file->lookup_message(field_desc->is_import(),
                field_desc->get_defined_filename(), field_desc->get_definedname());
            if (msg_desc->has_raw()) {
                m_implString += "    if (has_" + fieldName +"() && !this->calc_addr<" + variableType +
                    " *>(this->m_this.u.m_" + fieldName + ")->deserialize_raw(sgl, index, used_sge_size)) {\n" +
                    "        return false;\n" + "    }\n";
            }
        }
    }

    m_implString += "    return true;\n}\n\n";
}

string CppOneofProcessor::GenerateOneofSettingTemplate(const string& fieldName) const
{
    return "    if (!has_" + fieldName + "()) {\n" +
           "        clear_" + m_object_name + "();\n" +
           "        set_has_" + fieldName + "();\n" +
           "    }\n";
}

string CppOneofProcessor::generate_oneof_getting_template(const std::shared_ptr<const FieldDesc>& field_desc,
    const string& fieldName, const string& retStr) const
{
    string fieldOffset = field_desc->get_field_offset();
    string fieldSize = field_desc->get_field_size();

    return string() + "    uint32_t buffer_size = flowbuffer_size();\n" +
           "    if (!has_" + fieldName + "() || is_field_overflow(" + fieldOffset +
           ", " + fieldSize + ", buffer_size)) {\n" +
           "        return " + retStr + ";\n" +
           "    }\n";
}

void CppOneofProcessor::GenerateStaticFunction()
{
    m_headString += "class " + m_object_name + " {\npublic:\n";
    m_headString += "    static " + m_object_name + " *create(Flowbuffer *fb);\n";
    m_implString += m_object_name + " *" + m_object_name + "::create(Flowbuffer *fb)\n" +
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

void CppOneofProcessor::GenerateRawReleaseFunction()
{
    if (!m_object_desc->has_raw()) {
        return;
    }

    m_headString += "    void check_and_release_raw(uint64_t& freed_addr);\n";
    m_implString += "void " + m_object_name + "::check_and_release_raw(uint64_t& freed_addr)\n" +
        "{\n";

    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); ++i) {
        auto field_desc = m_object_desc->lookup_field(i);
        generate_single_raw_release_function(field_desc);
    }

    m_implString += "}\n";
}

void CppOneofProcessor::generate_single_raw_release_function(const std::shared_ptr<const FieldDesc>& field_desc)
{
    string fieldName = get_lower_fieldname(field_desc);
    auto type = field_desc->get_type();
    if (type == IDL_TYPE_RAWDATA) {
        m_implString += "    auto _" + fieldName + " = " + fieldName + "();\n" +
            "    release_raw(_" + fieldName + ", freed_addr);\n";
    } else if (type == IDL_TYPE_MESSAGE) {
        std::shared_ptr<MessageDesc> msg_desc = m_file->lookup_message(field_desc->is_import(),
            field_desc->get_defined_filename(), field_desc->get_definedname());
        if (msg_desc->has_raw()) {
            GenerateSingleNestedRawRelease(fieldName);
        }
    } else if (type == IDL_TYPE_UNION) {
        std::shared_ptr<OneofDesc> oneof_desc = m_file->lookup_oneof(field_desc->is_import(),
            field_desc->get_defined_filename(), field_desc->get_definedname());
        if (oneof_desc->has_raw()) {
            GenerateSingleNestedRawRelease(fieldName);
        }
    }
}

void CppOneofProcessor::generate_scalar_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string fieldName = get_lower_fieldname(field_desc);
    IdlType field_type = field_desc->get_type();

    m_headString += generate_deprecated_attribute(field_desc) +
                     "bool set_" + fieldName + "(" +
                     generate_cpptype_string(field_type) + " value);\n";
    m_implString += "bool " + m_object_name + "::set_" + fieldName + "(" +
                     generate_cpptype_string(field_type) + " value)\n" +
                     "{\n" +
                     GenerateOneofSettingTemplate(fieldName) +
                     "    m_this.u.m_" + fieldName + " = value;\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_string_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string fieldName = get_lower_fieldname(field_desc);

    m_headString += generate_deprecated_attribute(field_desc) +
                     "bool set_" + fieldName + "_from_msg(const char *value);\n";
    m_headString += generate_deprecated_attribute(field_desc) +
                     "bool set_" + fieldName + "_handle(const handle value);\n";

    m_implString += "bool " + m_object_name + "::set_" + fieldName + "_from_msg(const char *value)\n" +
                     "{\n" +
                     "    if (value == nullptr) {\n" +
                     "        return true;\n" +
                     "    }\n" +
                     GenerateOneofSettingTemplate(fieldName) +
                     "    m_this.u.m_" + fieldName + " = ((uint8_t *)value - get_base_addr() - OBJECT_OFFSET);\n" +
                     "    return true;\n" +
                     "}\n\n";
    m_implString += "bool " + m_object_name + "::set_" + fieldName + "_handle(const handle value)\n" +
                     "{\n" +
                     GenerateOneofSettingTemplate(fieldName) +
                     "    m_this.u.m_" + fieldName + " = value;\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_bytes_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string fieldName = get_lower_fieldname(field_desc);

    m_headString += generate_deprecated_attribute(field_desc) +
                     "bool set_" + fieldName + "_from_msg(const uint8_t *content);\n";
    m_headString += generate_deprecated_attribute(field_desc) +
                     "bool set_" + fieldName + "_handle(const handle value);\n";

    m_implString += "bool " + m_object_name + "::set_" + fieldName + "_from_msg(const uint8_t *content)\n" +
                     "{\n" +
                     "    if (content == nullptr) {\n" +
                     "        return true;\n" +
                     "    }\n" +
                     GenerateOneofSettingTemplate(fieldName) +
                     "    m_this.u.m_" + fieldName + " = (content - get_base_addr() - OBJECT_OFFSET);\n" +
                     "    return true;\n" +
                     "}\n\n";
    m_implString += "bool " + m_object_name + "::set_" + fieldName + "_handle (const handle value)\n" +
                     "{\n" +
                     GenerateOneofSettingTemplate(fieldName) +
                     "    m_this.u.m_" + fieldName + " = value;\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_enum_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string fieldName = get_lower_fieldname(field_desc);
    string variableType = CppCommon::get_variable_type(field_desc);

    m_headString += generate_deprecated_attribute(field_desc) +
                     "bool set_" + fieldName + "(" + variableType + " value);\n";
    m_implString += "bool " + m_object_name + "::set_" + fieldName + "(" + variableType + " value)\n" +
                     "{\n" +
                     GenerateOneofSettingTemplate(fieldName) +
                     "    m_this.u.m_" + fieldName + " = value;\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_array_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string fieldName = get_lower_fieldname(field_desc);
    string arraySize = to_string(field_desc->get_array_size());
    IdlType field_type = field_desc->get_type();

    m_headString += generate_deprecated_attribute(field_desc) +
                     "bool set_" + fieldName + "(uint32_t idx, " +
                     generate_cpptype_string(field_type) + " value);\n";
    m_implString += "bool " + m_object_name + "::set_" + fieldName + "(uint32_t idx, " +
                     generate_cpptype_string(field_type) + " value)" +
                     "{\n" +
                     "    if (idx >= " + arraySize + ") {\n" +
                     "        return false;\n" +
                     "    }\n" +
                     GenerateOneofSettingTemplate(fieldName) +
                     "    m_this.u.m_" + fieldName + "[idx] = value;\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_nested_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string fieldName = get_lower_fieldname(field_desc);
    string variableType = CppCommon::get_variable_type(field_desc);

    m_headString += generate_deprecated_attribute(field_desc) +
                     "bool set_" + fieldName + "(const " + variableType +
                     " *" + fieldName + ");\n";
    m_implString += "bool " + m_object_name + "::set_" + fieldName + "(const " +
                     variableType + " *" + fieldName + ")\n" +
                     "{\n" +
                     "    if (" + fieldName + " == nullptr) {\n" +
                     "        m_this.u.m_" + fieldName + " = 0;\n" +
                     "        return true;\n" +
                     "    }\n" +
                     GenerateOneofSettingTemplate(fieldName) +
                     "    m_this.u.m_" + fieldName + " = " + fieldName + "->get_self();\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_oneof_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    this->generate_nested_set_code(field_desc);
}

void CppOneofProcessor::generate_rawdata_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string fieldName = get_lower_fieldname(field_desc);

    m_headString += generate_deprecated_attribute(field_desc) +
        "bool set_" + fieldName + "(const Raw &_raw);\n";
    m_implString += "bool " + m_object_name + "::set_" + fieldName + "(const Raw &_raw)\n"
        "{\n" +
        GenerateOneofSettingTemplate(fieldName) +
        "    RawData *_rawdata = &m_this.u.m_" + fieldName + ";\n" +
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
    string fieldName = get_lower_fieldname(field_desc);
    IdlType field_type = field_desc->get_type();

    m_headString += generate_deprecated_attribute(field_desc) + generate_cpptype_string(field_type) +
                     " " + fieldName + "() const;\n";
    m_implString += generate_cpptype_string(field_type) +
        " " + m_object_name + "::" + fieldName + "() const\n" +
        "{\n" +
        generate_oneof_getting_template(field_desc, fieldName, "0") +
        "    return m_this.u.m_" + fieldName + ";\n" +
        "}\n" +
        "\n";
}

void CppOneofProcessor::generate_string_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string fieldName = get_lower_fieldname(field_desc);

    m_headString += generate_deprecated_attribute(field_desc) +
                     "std::string " + fieldName + "() const;\n";
    m_headString += generate_deprecated_attribute(field_desc) +
                     "const char *chars_" + fieldName + "() const;\n";
    m_headString += generate_deprecated_attribute(field_desc) +
                     "handle " + fieldName + "_handle() const;\n";

    m_implString += "std::string " + m_object_name + "::" + fieldName + "() const\n" +
                     "{\n" +
                     generate_oneof_getting_template(field_desc, fieldName, "std::string(\"\")") +
                     "    if (m_this.u.m_" + fieldName +" == 0 || is_handle_overflow(m_this.u.m_" + fieldName +
                     ", OBJECT_OFFSET, buffer_size) || " + "is_string_overflow(m_this.u.m_" +
                     fieldName +", buffer_size)) {\n" +
                     "        return \"\";\n" +
                     "    }\n" +
                     "    uint8_t *str_addr = (uint8_t *)(get_base_addr() + this->m_this.u.m_" +
                     fieldName + " + OBJECT_OFFSET);\n" +
                     "    uint32_t str_size = *(uint32_t *)(str_addr - OBJECT_OFFSET);\n" +
                     "    return std::string((char *)str_addr, str_size - 1);\n" +
                     "}\n\n";
    m_implString += "const char *" + m_object_name + "::chars_" + fieldName + "() const\n" +
                     "{\n" +
                     generate_oneof_getting_template(field_desc, fieldName, "nullptr") +
                     "    if (m_this.u.m_" + fieldName +" == 0 || is_handle_overflow(m_this.u.m_" + fieldName +
                     ", OBJECT_OFFSET, buffer_size) || " + "is_string_overflow(m_this.u.m_" +
                     fieldName +", buffer_size)) {\n" +
                     "        return nullptr;\n" +
                     "    }\n" +
                     "    uint8_t *str_addr = (uint8_t *)(get_base_addr() + this->m_this.u.m_" +
                     fieldName + " + OBJECT_OFFSET);\n" +
                     "    return (char *)str_addr;\n" +
                     "}\n\n";
    m_implString += "handle " + m_object_name + "::" + fieldName + "_handle() const\n" +
                     "{\n" +
                     generate_oneof_getting_template(field_desc, fieldName, "0") +
                     "    return this->m_this.u.m_" + fieldName + ";\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_bytes_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string fieldName = get_lower_fieldname(field_desc);
    string fieldOffset = field_desc->get_field_offset();
    string fieldSize = field_desc->get_field_size();
    string fieldHandle = "m_this.u.m_" + fieldName;

    m_headString += generate_deprecated_attribute(field_desc) +
                     "void " + fieldName + "(uint8_t *&content, uint32_t &length) const;\n";
    m_headString += generate_deprecated_attribute(field_desc) +
                     "handle " + fieldName + "_handle() const;\n";

    m_implString += "void " + m_object_name + "::" + fieldName + "(uint8_t *&content, uint32_t &length) const\n" +
                     "{\n" +
                     "    if (!has_" + fieldName + "()) {\n" +
                     "        length = 0;\n" +
                     "        content = nullptr;\n" +
                     "        return;\n" +
                     "    }\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_overflow(" + fieldOffset + ", "+ fieldSize + ", buffer_size) || " +
                     fieldHandle +" == 0 ||\n" +
                     "        is_handle_overflow(" + fieldHandle +", OBJECT_OFFSET, buffer_size) ||\n" +
                     "        is_string_overflow(" + fieldHandle +", buffer_size)) {\n" +
                     "        content = nullptr;\n" +
                     "        length = 0;\n"
                     "        return;\n" +
                     "    }\n" +
                     "    uint8_t *content_addr = m_this.u.m_" + fieldName + " + get_base_addr();\n"
                     "    length = *(uint32_t *)(content_addr);\n" +
                     "    content = (uint8_t *)(content_addr + OBJECT_OFFSET);\n" +
                     "}\n\n";
    m_implString += "handle " + m_object_name + "::" + fieldName + "_handle() const \n" +
                     "{\n" +
                     generate_oneof_getting_template(field_desc, fieldName, "0") +
                     "    return this->m_this.u.m_" + fieldName + ";\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_enum_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string fieldName = get_lower_fieldname(field_desc);
    string variableType = CppCommon::get_variable_type(field_desc);

    m_headString += generate_deprecated_attribute(field_desc) + variableType + " " + fieldName + "() const;\n";
    m_implString += variableType + " " + m_object_name + "::" + fieldName + "() const\n" +
                     "{\n" +
                     generate_oneof_getting_template(field_desc, fieldName, variableType + "_MIN") +
                     "    return m_this.u.m_" + fieldName + ";\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_array_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string fieldName = get_lower_fieldname(field_desc);
    IdlType field_type = field_desc->get_type();
    string arraySize = to_string(field_desc->get_array_size());

    m_headString += generate_deprecated_attribute(field_desc) + generate_cpptype_string(field_type) +
                     " " + fieldName + "(uint32_t idx) const;\n";
    m_implString += generate_cpptype_string(field_type) +
        " " + m_object_name + "::" + fieldName + "(uint32_t idx) const\n" +
        "{\n" +
        generate_oneof_getting_template(field_desc, fieldName, "0") +
        "    if (idx >= " + arraySize + ") {\n" +
        "        return 0;\n" +
        "    }\n" +
        "    return m_this.u.m_" + fieldName + "[idx];\n" +
        "}\n" +
        "\n";
}

void CppOneofProcessor::generate_nested_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string fieldName = get_lower_fieldname(field_desc);
    string fieldHandle = "m_this.u.m_" + fieldName;
    string variableType = CppCommon::get_variable_type(field_desc);

    m_headString += generate_deprecated_attribute(field_desc) + variableType + " *" + fieldName + "() const;\n";
    m_implString += variableType + " *" + m_object_name + "::" + fieldName + "() const\n" +
                     "{\n" +
                     generate_oneof_getting_template(field_desc, fieldName, "nullptr") +
                     "    if (" + fieldHandle + " == 0 || " +
                     "is_handle_overflow(" + fieldHandle +", FLOWBUF_LAYOUT_HEADER_SIZE, buffer_size) || " +
                     "is_message_invalid(" + fieldHandle +", buffer_size)) {\n" +
                     "        return nullptr;\n" +
                     "    }\n" +
                     "    return calc_addr<" + variableType + "*>(" + fieldHandle + ");\n" +
                     "}\n\n";
}

void CppOneofProcessor::generate_oneof_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    generate_nested_get_code(field_desc);
}

void CppOneofProcessor::generate_rawdata_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string fieldName = get_lower_fieldname(field_desc);

    m_headString += generate_deprecated_attribute(field_desc) + "Raw " + fieldName + "();\n";
    m_implString += "Raw " + m_object_name + "::" + fieldName + "()\n" +
        "{\n" +
        "    Raw _raw;\n" +
        "    if (!has_" + fieldName + "()) {\n" +
        "        static Raw zero_raw;\n"
        "        return zero_raw;\n" +
        "    }\n" +
        "    RawData *_rawdata = &m_this.u.m_" + fieldName + ";\n" +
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
