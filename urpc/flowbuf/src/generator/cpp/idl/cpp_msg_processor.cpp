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

#include "cpp_msg_processor.h"
#include <string>
#include "cpp_common.h"
#include "flowbuffer.h"

namespace flowbuf {
namespace cpp {

using namespace std;

void CppMsgProcessor::generate_field_offset()
{
    uint32_t field_offset = FLOWBUF_LAYOUT_HEADER_SIZE;
    uint32_t field_size = 0;
    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); ++i) {
        auto field_desc = m_object_desc->lookup_field(i);
        IdlType field_type = field_desc->get_field_type();
        if (field_type == IDL_TYPE_ARRAY) {
            field_size = field_desc->get_array_size() * generate_cpptype_size(field_desc->get_type());
        } else {
            field_size = generate_cpptype_size(field_type);
        }
        field_desc->set_field_size(to_string(field_size));
        field_desc->set_field_offset(to_string(field_offset));
        field_offset += field_size;
    }
}

void CppMsgProcessor::generate_self_definition()
{
    m_head_string += "struct " + m_object_name + "this {\n";
    m_head_string += "        uint32_t _size;\n        handle _self;\n";
    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); ++i) {
        auto field_desc = m_object_desc->lookup_field(i);
        IdlType field_type = field_desc->get_type();
        string field_name = get_lower_fieldname(field_desc);
        if (field_desc->get_array_size() > 0) {
            m_head_string += "        " + generate_cpptype_string(field_type) + " m_" + field_name +
                             "[" + to_string(field_desc->get_array_size()) + "];\n";
        } else if (field_desc->is_repeated()) {
            m_head_string += "        handle m_" + field_name + ";\n";
        } else if (is_scalar_type(field_type)) {
            m_head_string += field_type == IDL_TYPE_BOOL ? "        uint8_t m_" + field_name + ";\n" :
            "        " + generate_cpptype_string(field_type) + " m_" + field_name + ";\n";
        } else if (field_type == IDL_TYPE_ENUM) {
            m_head_string += "        " + CppCommon::get_variable_type(field_desc) +
                             " m_" + field_name + ";\n";
        } else if (field_type == IDL_TYPE_RAWDATA) {
            m_head_string += "        RawData m_" + field_name + ";\n";
        } else {
            m_head_string += "        handle m_" + field_name + ";\n";
        }
    }

    m_head_string += "    } __attribute__((packed)) m_this;\n\n";

    generate_check_field_function();

    m_head_string += "};\n";
}

void CppMsgProcessor::generate_field_function()
{
    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); ++i) {
        auto field_desc = m_object_desc->lookup_field(i);
        if (field_desc->get_array_size() > 0) {
            generate_array_code(field_desc);
        } else if (field_desc->is_repeated()) {
            generate_vector_code(field_desc);
        } else if (field_desc->get_type() == IDL_TYPE_MAP) {
            generate_map_code(field_desc);
        } else {
            generate_single_code(field_desc);
        }
    }

    generate_helper_code();
}

void CppMsgProcessor::generate_rawdata_vector_serialize(bool has_repeated_rawdata)
{
    if (!has_repeated_rawdata) {
        return;
    }

    m_head_string += "    bool serialize_raw_vector(struct FlowbufSglDynamic *sgl, uint32_t &index,";
    m_head_string += " handle vector_offset, uint32_t &offset)\n";
    m_head_string += "    {\n";
    m_head_string += "        uint8_t *addr = this->calc_addr<uint8_t *>(vector_offset);\n";
    m_head_string += "        uint32_t size = *(uint32_t *)addr;\n";
    m_head_string += "        RawData *_rawdata = (RawData *)(addr + OBJECT_OFFSET);\n";
    m_head_string += "        for (uint32_t i = 0; i < size; ++i, _rawdata++) {\n";
    m_head_string += "            if (_rawdata->len == 0) {\n";
    m_head_string += "                continue;\n";
    m_head_string += "            }\n";
    m_head_string += "            if (!serialize_rawdata(*sgl, index++, *_rawdata, offset)) {\n";
    m_head_string += "                return false;\n";
    m_head_string += "            }\n";
    m_head_string += "        }\n\n";

    m_head_string += "        return true;\n";
    m_head_string += "    }\n";
}

void CppMsgProcessor::generate_rawdata_serialize()
{
    bool has_repeated_rawdata = false;

    m_head_string += "    bool serialize_raw(struct FlowbufSglDynamic *sgl, uint32_t &index, uint32_t &offset);\n";
    m_impl_string += "bool " + CppCommon::get_real_full_name(m_object_desc->get_fullname()) +
        "::serialize_raw(struct FlowbufSglDynamic *sgl, uint32_t &index, uint32_t &offset)\n{\n";

    for (uint32_t i = 0; i < m_object_desc->field_count(); ++i) {
        auto field_desc = m_object_desc->lookup_field(i);
        if (field_desc->is_repeated()) {
            generate_repeated_rawdata_serialize(field_desc, has_repeated_rawdata);
        } else {
            generate_single_rawdata_serialize(field_desc);
        }
    }

    m_impl_string += "    return true;\n}\n\n";
    generate_rawdata_vector_serialize(has_repeated_rawdata);
}

void CppMsgProcessor::generate_single_rawdata_serialize(const std::shared_ptr<FieldDesc>& field_desc)
{
    auto type = field_desc->get_type();
    string field_name = get_lower_fieldname(field_desc);
    string variable_type = CppCommon::get_variable_type(field_desc);

    if (type == IDL_TYPE_RAWDATA) {
        m_impl_string += "    if ((m_this.m_" + field_name + ".len > 0) && " +
            "!serialize_rawdata(*sgl, index++, m_this.m_" + field_name + ", offset)) {\n" +
            "        return false;\n" +
            "    }\n";
    } else if (type == IDL_TYPE_MESSAGE) {
        std::shared_ptr<MessageDesc> msg_desc = m_file->lookup_message(field_desc->is_import(),
            field_desc->get_defined_filename(), field_desc->get_definedname());
        if (msg_desc->has_raw()) {
            generate_single_nested_raw_serialize(variable_type, field_name);
        }
    } else if (type == IDL_TYPE_UNION) {
        std::shared_ptr<OneofDesc> oneof_desc = m_file->lookup_oneof(field_desc->is_import(),
            field_desc->get_defined_filename(), field_desc->get_definedname());
        if (oneof_desc->has_raw()) {
            generate_single_nested_raw_serialize(variable_type, field_name);
        }
    }
}

void CppMsgProcessor::generate_single_nested_raw_serialize(const string& variable_type, const string& field_name)
{
    m_impl_string += "    if ((this->m_this.m_" + field_name + " != 0) && " +
        "!this->calc_addr<" + variable_type + " *>(this->m_this.m_" + field_name +
        ")->serialize_raw(sgl, index, offset)) {\n" +
        "        return false;\n" +
        "    }\n";
}

void CppMsgProcessor::generate_repeated_rawdata_serialize(const std::shared_ptr<FieldDesc>& field_desc,
                                                          bool& has_repeated_rawdata)
{
    auto type = field_desc->get_type();
    string field_name = get_lower_fieldname(field_desc);
    string variable_type = CppCommon::get_variable_type(field_desc);

    if (type == IDL_TYPE_RAWDATA) {
        has_repeated_rawdata = true;
        m_impl_string += "    if ((this->m_this.m_" + field_name + " != 0) && " +
            "!this->serialize_raw_vector(sgl, index, m_this.m_" +
            field_name + ", offset)) {\n" +
            "        return false;\n" +
            "    }\n";
    } else if (type == IDL_TYPE_MESSAGE) {
        std::shared_ptr<MessageDesc> msg_desc = m_file->lookup_message(field_desc->is_import(),
            field_desc->get_defined_filename(), field_desc->get_definedname());
        if (msg_desc->has_raw()) {
            generate_repeated_nested_raw_serialize(variable_type, field_name);
        }
    } else if (type == IDL_TYPE_UNION) {
        std::shared_ptr<OneofDesc> oneof_desc = m_file->lookup_oneof(field_desc->is_import(),
            field_desc->get_defined_filename(), field_desc->get_definedname());
        if (oneof_desc->has_raw()) {
            generate_repeated_nested_raw_serialize(variable_type, field_name);
        }
    }
}

void CppMsgProcessor::generate_repeated_nested_raw_serialize(const string& variable_type, const string& field_name)
{
    m_impl_string += "    std::vector<" + variable_type + " *> " + field_name + "_vec = this->" +
        field_name + "();\n" +
        "    for (uint32_t k = 0; k < " + field_name + "_vec.size(); ++k) {\n" +
        "        if (" + field_name + "_vec[k] != nullptr && !" + field_name +
        "_vec[k]->serialize_raw(sgl, index, offset)) {\n" +
        "            return false;\n" +
        "        }\n" +
        "    }\n";
}

void CppMsgProcessor::generate_rawdata_deserialize()
{
    m_head_string +=
        "    bool deserialize_raw(FlowbufSglDynamic const& sgl, uint32_t& index, uint64_t& used_sge_size);\n\n";

    m_impl_string += "bool " + CppCommon::get_real_full_name(m_object_desc->get_fullname()) +
    "::deserialize_raw(FlowbufSglDynamic const& sgl, uint32_t& index, uint64_t& used_sge_size)\n{\n";

    for (uint32_t i = 0; i < m_object_desc->field_count(); ++i) {
        auto field_desc = m_object_desc->lookup_field(i);
        if (field_desc->is_repeated()) {
            generate_repeated_rawdata_deserialize(field_desc);
        } else {
            generate_single_rawdata_deserialize(field_desc);
        }
    }

    m_impl_string += "    return true;\n}\n\n";
}

void CppMsgProcessor::generate_single_rawdata_deserialize(const std::shared_ptr<FieldDesc>& field_desc)
{
    auto type = field_desc->get_type();
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();
    string variable_type = CppCommon::get_variable_type(field_desc);

    if (type == IDL_TYPE_RAWDATA) {
        m_impl_string +=
            "    if (!is_field_incompatible(" + field_offset + ", "+ field_size + ") && " +
            "!is_field_overflow(" + field_offset + ", "+ field_size + ", flowbuffer_size()) &&\n" +
            "        !deserialize_single_raw(sgl, index, this->m_this.m_" + field_name + ", used_sge_size)) {\n" +
            "        return false;\n" +
            "    }\n";
    } else if (type == IDL_TYPE_MESSAGE) {
        std::shared_ptr<MessageDesc> msg_desc = m_file->lookup_message(field_desc->is_import(),
            field_desc->get_defined_filename(), field_desc->get_definedname());
        if (msg_desc->has_raw()) {
            generate_single_nested_raw_deserialize(variable_type, field_name);
        }
    } else if (type == IDL_TYPE_UNION) {
        std::shared_ptr<OneofDesc> oneof_desc = m_file->lookup_oneof(field_desc->is_import(),
            field_desc->get_defined_filename(), field_desc->get_definedname());
        if (oneof_desc->has_raw()) {
            generate_single_nested_raw_deserialize(variable_type, field_name);
        }
    }
}

void CppMsgProcessor::generate_single_nested_raw_deserialize(const string& variable_type, const string& field_name)
{
    m_impl_string += "    " + variable_type + "* _" + field_name + " = this->" + field_name + "();\n" +
        "    if (_" + field_name + " != nullptr && !_" + field_name +
        "->deserialize_raw(sgl, index, used_sge_size)) {\n" +
        "        return false;\n" +
        "    }\n";
}

void CppMsgProcessor::generate_repeated_rawdata_deserialize(const std::shared_ptr<FieldDesc>& field_desc)
{
    auto type = field_desc->get_type();
    string field_name = get_lower_fieldname(field_desc);
    string variable_type = CppCommon::get_variable_type(field_desc);

    if (type == IDL_TYPE_RAWDATA) {
        m_impl_string += "    uint8_t *" + field_name + "_addr = this->calc_addr<uint8_t *>(this->m_this.m_" +
            field_name +");\n" +
            "    uint32_t "+ field_name + "size = " + field_name + "_size();\n" +
            "    for (uint32_t i = 0; i < " + field_name + "size; ++i) {\n" +
            "        RawData *_rawdata = (RawData *)(" + field_name +
            "_addr + OBJECT_OFFSET + i * sizeof(RawData));\n" +
            "        if (!deserialize_single_raw(sgl, index, *_rawdata, used_sge_size)) {\n" +
            "            return false;\n" +
            "        }\n" +
            "    }\n";
    } else if (type == IDL_TYPE_MESSAGE) {
        std::shared_ptr<MessageDesc> msg_desc = m_file->lookup_message(field_desc->is_import(),
            field_desc->get_defined_filename(), field_desc->get_definedname());
        if (msg_desc->has_raw()) {
            generate_repeated_nested_raw_deserialize(variable_type, field_name);
        }
    } else if (type == IDL_TYPE_UNION) {
        std::shared_ptr<OneofDesc> oneof_desc = m_file->lookup_oneof(field_desc->is_import(),
            field_desc->get_defined_filename(), field_desc->get_definedname());
        if (oneof_desc->has_raw()) {
            generate_repeated_nested_raw_deserialize(variable_type, field_name);
        }
    }
}

void CppMsgProcessor::generate_repeated_nested_raw_deserialize(const string& variable_type, const string& field_name)
{
    m_impl_string += "    std::vector<" + variable_type + " *> " + field_name + "_vec = this->" +
        field_name + "();\n" +
        "    for (uint32_t k = 0; k < " + field_name + "_vec.size(); ++k) {\n" +
        "        if (" + field_name + "_vec[k] != nullptr && !" + field_name +
        "_vec[k]->deserialize_raw(sgl, index, used_sge_size)) {\n" +
        "            return false;\n" +
        "        }\n" +
        "    }\n";
}

void CppMsgProcessor::generate_static_function()
{
    m_head_string += "class " + m_object_name + " {\npublic:\n";
    if (m_object_desc->field_count() == 0) {
        m_head_string += "    static " + m_object_name + " *create(Flowbuffer *fb);\n";
        m_impl_string += m_object_name + "* " + m_object_name + "::create(Flowbuffer *fb)\n" +
            "{\n" +
            "    if (fb == nullptr) {\n" +
            "        return nullptr;\n" + "    }\n" +
            "    struct " + m_object_name + "this *rst = (struct " + m_object_name + "this" +
            " *)fb->fb_alloc(sizeof(m_this));\n" +
            "    if (rst == nullptr) {\n" +
            "        return nullptr;\n" +
            "    }\n" +
            "    rst->_size = sizeof(m_this);\n" +
            "    rst->_self = fb->calc_offset((uint8_t*)rst);\n" +
            "    return (" + m_object_name + " *)rst;\n" +
            "}\n";
    } else {
        generate_param_construction();
    }
}

void CppMsgProcessor::generate_raw_release_function()
{
    if (!m_object_desc->has_raw()) {
        return;
    }

    m_head_string += "    void check_and_release_raw(uint64_t& freed_addr);\n";
    m_impl_string += "void " + m_object_name +
        "::check_and_release_raw(uint64_t& freed_addr)\n" +
        "{\n";

    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); ++i) {
        auto field_desc = m_object_desc->lookup_field(i);
        if (field_desc->is_repeated()) {
            generate_repeated_raw_release_function(field_desc);
        } else {
            generate_single_raw_release_function(field_desc);
        }
    }

    m_impl_string += "}\n\n";
}

void CppMsgProcessor::generate_param_construction()
{
    string param_rst = "";
    string func_body_rst = "";
    string param_default = "";
    string param_default_body = "";

    for (uint32_t i = 0; i < static_cast<uint32_t>(m_object_desc->field_count()); ++i) {
        auto field_desc = m_object_desc->lookup_field(i);
        if (field_desc->get_array_size() > 0) {
            generate_array_construction(field_desc, param_rst, func_body_rst);
        } else if (field_desc->is_repeated()) {
            generate_vector_construction(field_desc, param_rst, func_body_rst);
        } else if (field_desc->get_type() == IDL_TYPE_MAP) {
            generate_map_construction(field_desc, param_rst, func_body_rst);
        } else {
            generate_single_construction(field_desc, param_rst, func_body_rst, param_default, param_default_body);
        }
    }

    param_rst += param_default;
    param_rst = param_rst.substr(0, param_rst.size() - PARAM_TAIL_LENGTH);

    if (m_default_field_num < static_cast<uint32_t>(m_object_desc->field_count())) {
        m_head_string += "    static " + m_object_name + " *create(Flowbuffer *fb)\n" +
                         "    {\n" +
                         "        if (fb == nullptr) {\n" +
                         "            return nullptr;\n" +
                         "        }\n" +
                         "        struct " + m_object_name + "this *rst = (struct " + m_object_name + "this" +
                         " *)fb->fb_alloc(sizeof(m_this));\n" +
                         "        if (rst == nullptr) {\n" +
                         "            return nullptr;\n" +
                         "        }\n" +
                         "        rst->_size = sizeof(m_this);\n" +
                         "        rst->_self = fb->calc_offset((uint8_t*)rst);\n" +
                         "        " + m_object_name + " *r = (" + m_object_name + " *)rst;\n" +
                         param_default_body +
                         "        return r;\n" +
                         "    }\n\n";
    }

    if (!param_rst.empty()) {
        m_head_string += "    static " + m_object_name + " *create(Flowbuffer *fb, " +
            param_rst + ")\n" +
            "    {\n" +
            "        if (fb == nullptr) {\n            return nullptr;\n        }\n        struct " +
            m_object_name + "this *_this = (struct " + m_object_name + "this" +
            " *)fb->fb_alloc(sizeof(m_this));\n" +
            "        if (_this == nullptr) {\n" +
            "            return nullptr;\n" +
            "        }\n" +
            "        _this->_size = sizeof(m_this);\n" +
            "        _this->_self = fb->calc_offset((uint8_t*)_this);\n" +
            "        " + m_object_name + " *rst = (" + m_object_name + " *)_this;\n" +
            func_body_rst +
            "        return rst;\n" +
            "    }\n\n";
    }
}

void CppMsgProcessor::generate_array_construction(const shared_ptr<const FieldDesc>& field_desc,
    string& input_param, string& func_body_str) const
{
    auto type = field_desc->get_type();
    string name_str = get_lower_fieldname(field_desc);

    string type_str = generate_cpptype_string(field_desc->get_type());
    if (is_scalar_type(type)) {
        input_param += type_str + " *" + name_str + "_arr, uint32_t " + name_str + "_size, ";
    } else {
        return;
    }

    func_body_str += "        if (!rst->set_" + name_str + "(" + name_str + "_arr, " + name_str + "_size)) {\n" +
                     "            return nullptr;\n" +
                     "        }\n";
}

void CppMsgProcessor::generate_vector_construction(const shared_ptr<const FieldDesc>& field_desc,
    string& input_param, string& func_body_str) const
{
    auto type = field_desc->get_type();
    string name_str = get_lower_fieldname(field_desc);
    string type_str = generate_cpptype_string(field_desc->get_type());

    if (is_scalar_type(type)) {
        input_param += "const std::vector<" + type_str + ">&" + name_str + ", ";
    } else if (type == IDL_TYPE_STRING) {
        input_param += "const std::vector<std::string>&" + name_str + ", ";
    } else if (type == IDL_TYPE_BYTES) {
        input_param += "const std::vector<std::pair<uint8_t *, uint32_t>>& " + name_str + ", ";
    } else if (type == IDL_TYPE_MESSAGE) {
        input_param += "const std::vector<" + CppCommon::get_variable_type(field_desc) + " *>&" + name_str + ", ";
    } else if (type == IDL_TYPE_UNION) {
        input_param += "const std::vector<" + CppCommon::get_variable_type(field_desc) + " *>&" + name_str + ", ";
    } else if (type == IDL_TYPE_RAWDATA) {
        input_param += "const std::vector<Raw>&" + name_str + ", ";
    }
    func_body_str += "        if (!rst->set_" + name_str + "(fb, " + name_str + ")) {\n" +
                     "            return nullptr;\n" +
                     "        }\n";
}

void CppMsgProcessor::generate_map_construction(const shared_ptr<const FieldDesc>& field_desc,
    string& input_param, string& func_body_str) const
{
    string field_name = get_lower_fieldname(field_desc);
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    IdlType key_type = map_desc->get_key_type();
    IdlType value_type = map_desc->get_value_type();
    string value_name = CppCommon::get_variable_type(map_desc);
    string key_str;

    if (is_scalar_type(key_type)) {
        key_str = "const std::map<" + generate_cpptype_string(key_type) + ", ";
    } else if (key_type == IDL_TYPE_STRING) {
        key_str = "const std::map<std::string, ";
    }

    if (is_scalar_type(value_type)) {
        input_param += key_str + generate_cpptype_string(value_type) + "> " + field_name + ", ";
    } else if (value_type == IDL_TYPE_STRING) {
        input_param += key_str + "std::string> " + field_name + ", ";
    } else if (value_type == IDL_TYPE_BYTES) {
        input_param += key_str + "std::pair<uint8_t *, uint32_t>> " + field_name + ", ";
    } else if (value_type == IDL_TYPE_ENUM) {
        input_param += key_str + value_name + "> " + field_name + ", ";
    } else if (value_type == IDL_TYPE_MESSAGE || value_type == IDL_TYPE_UNION) {
        input_param += key_str + value_name + " *> " + field_name + ", ";
    }

    func_body_str += "        if (!rst->set_" + field_name + "(fb, " + field_name + ")) {\n" +
                     "            return nullptr;\n" +
                     "        }\n";
}

void CppMsgProcessor::generate_default_param_limit(const shared_ptr<const FieldDesc>& field_desc,
    string& param_default_str) const
{
    auto type = field_desc->get_type();
    string param_type_str = generate_cpptype_string(type);

    if (is_scalar_type(type)) {
        if (param_default_str == "inf") {
            param_default_str = "std::numeric_limits<" + param_type_str + ">::infinity()";
        } else if (param_default_str == "-inf") {
            param_default_str = "-std::numeric_limits<" + param_type_str + ">::infinity()";
        } else if (param_default_str == "nan") {
            param_default_str = "std::numeric_limits<" + param_type_str + ">::quiet_NaN()";
        } else if (param_default_str == "-nan") {
            param_default_str = "-std::numeric_limits<" + param_type_str + ">::quiet_NaN()";
        }
    }
}

void CppMsgProcessor::generate_default_param_construction(const shared_ptr<const FieldDesc>& field_desc,
    string& param_default_str, string& param_default_body_str) const
{
    auto type = field_desc->get_type();
    string name_str = get_lower_fieldname(field_desc);
    string type_str = generate_cpptype_string(type);
    string default_str = field_desc->get_default_value();

    if (is_scalar_type(type)) {
        generate_default_param_limit(field_desc, default_str);
        param_default_str += type_str + " " + name_str + " = " + default_str + ", ";
        param_default_body_str +=
            "        if (!r->set_" + name_str + "(" + default_str + ")) {\n" +
            "            return nullptr;\n" +
            "        }\n";
    } else if (type == IDL_TYPE_STRING) {
        param_default_str += "std::" + type_str + " " + name_str + " = \"" + default_str + "\", ";
        param_default_body_str +=
            "        if (!r->set_" + name_str + "(fb, std::string(\"" + default_str + "\"))) {\n" +
            "            return nullptr;\n" +
            "        }\n";
    } else if (type == IDL_TYPE_ENUM) {
        string enum_type = CppCommon::get_variable_type(field_desc);
        string prefix = CppCommon::get_enum_prefix(field_desc->get_definedname());
        param_default_str += enum_type + " " + name_str + " = " + enum_type + "::" +
                       prefix + default_str + ", ";
        param_default_body_str +=
            "        if (!r->set_" + name_str + "(" + enum_type + "::" + prefix + default_str + ")) {\n" +
            "            return nullptr;\n" +
            "        }\n";
    }
}

void CppMsgProcessor::generate_single_construction(const shared_ptr<const FieldDesc>& field_desc,
    string& input_param, string& func_body_str, string& param_default_str,
    string& param_default_body_str)
{
    auto type = field_desc->get_type();
    string name_str = get_lower_fieldname(field_desc);
    string type_str = generate_cpptype_string(type);

    if (is_scalar_type(type) || type == IDL_TYPE_MESSAGE || type == IDL_TYPE_UNION ||
        type == IDL_TYPE_ENUM || type == IDL_TYPE_RAWDATA) {
        func_body_str += "        if (!rst->set_" + name_str + "(" + name_str + ")) {\n" +
                         "            return nullptr;\n" +
                         "        }\n";
    } else if (type == IDL_TYPE_BYTES) {
        func_body_str += "        if (!rst->set_" + name_str + "(fb, " + name_str +"_content, " + name_str +
                         "_length)) {\n" +
                         "            return nullptr;\n" +
                         "        }\n";
    } else {
        func_body_str += "        if (!rst->set_" + name_str + "(fb, " + name_str + ")) {\n" +
                         "            return nullptr;\n" +
                         "        }\n";
    }

    if (field_desc->has_default()) {
        m_default_field_num++;
        generate_default_param_construction(field_desc, param_default_str, param_default_body_str);
        return;
    }

    auto variable_type = CppCommon::get_variable_type(field_desc);
    if (is_scalar_type(type)) {
        input_param += type_str + " " + name_str + ", ";
    } else if (type == IDL_TYPE_STRING) {
        input_param += "const std::string& " + name_str + ", ";
    } else if (type == IDL_TYPE_BYTES) {
        input_param += "uint8_t *" + name_str + "_content, uint32_t " + name_str + "_length, ";
    } else if (type == IDL_TYPE_ENUM) {
        input_param += type_str + " " + variable_type + " " + name_str + ", ";
    } else if (type == IDL_TYPE_MESSAGE) {
        input_param += variable_type +
            " *" + name_str + ", ";
    } else if (type == IDL_TYPE_UNION) {
        input_param += variable_type + " *" + name_str + ", ";
    } else if (type == IDL_TYPE_RAWDATA) {
        input_param += "const Raw &" + name_str + ", ";
    } else {
        return;
    }
}

string CppMsgProcessor::generate_field_checker(const shared_ptr<const FieldDesc>& field_desc,
    const std::string& ret_str) const
{
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();
    auto type = field_desc->get_field_type();
    string condition = "is_field_incompatible(" + field_offset + ", " + field_size +
         ") || is_field_overflow(" + field_offset + ", " + field_size + ", flowbuffer_size())";

    if (type == IDL_TYPE_STRING || type == IDL_TYPE_BYTES || type == IDL_TYPE_MAP || type == IDL_TYPE_VERTOR) {
        condition += " || fb == nullptr";
    }

    return "    if (" + condition + ") {\n" +
           "        return " + ret_str + ";\n" +
           "    }\n";
}

void CppMsgProcessor::generate_vector_code(const shared_ptr<const FieldDesc>& field_desc)
{
    auto type = field_desc->get_type();
    if (is_scalar_type(type)) {
        generate_scalar_vector_get_code(field_desc);
        generate_scalar_vector_set_code(field_desc);
    } else if (type == IDL_TYPE_STRING) {
        generate_string_vector_get_code(field_desc);
        generate_string_vector_set_code(field_desc);
    } else if (type == IDL_TYPE_BYTES) {
        generate_bytes_vector_get_code(field_desc);
        generate_bytes_vector_set_code(field_desc);
    } else if (type == IDL_TYPE_MESSAGE) {
        generate_message_vector_get_code(field_desc);
        generate_message_vector_set_code(field_desc);
    } else if (type == IDL_TYPE_UNION) {
        generate_oneof_vector_get_code(field_desc);
        generate_oneof_vector_set_code(field_desc);
    } else if (type == IDL_TYPE_RAWDATA) {
        generate_rawdata_vector_get_code(field_desc);
        generate_rawdata_vector_set_code(field_desc);
    }
}

void CppMsgProcessor::generate_map_code(const shared_ptr<const FieldDesc>& field_desc)
{
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    IdlType key_type = map_desc->get_key_type();
    IdlType value_type = map_desc->get_value_type();

    if (is_scalar_type(key_type)) {
        if (is_scalar_type(value_type)) {
            generate_scalar_map_scalar_get_code(field_desc);
            generate_scalar_map_scalar_set_code(field_desc);
        } else if (value_type == IDL_TYPE_STRING) {
            generate_scalar_map_string_get_code(field_desc);
            generate_scalar_map_string_set_code(field_desc);
        } else if (value_type == IDL_TYPE_BYTES) {
            generate_scalar_map_bytes_get_code(field_desc);
            generate_scalar_map_bytes_set_code(field_desc);
        } else if (value_type == IDL_TYPE_ENUM) {
            generate_scalar_map_enum_get_code(field_desc);
            generate_scalar_map_enum_set_code(field_desc);
        } else if (value_type == IDL_TYPE_MESSAGE || value_type == IDL_TYPE_UNION) {
            generate_scalar_map_nested_get_code(field_desc);
            generate_scalar_map_nested_set_code(field_desc);
        }
    } else if (key_type == IDL_TYPE_STRING) {
        if (is_scalar_type(value_type)) {
            generate_string_map_scalar_get_code(field_desc);
            generate_string_map_scalar_set_code(field_desc);
        } else if (value_type == IDL_TYPE_STRING) {
            generate_string_map_string_get_code(field_desc);
            generate_string_map_string_set_code(field_desc);
        } else if (value_type == IDL_TYPE_BYTES) {
            generate_string_map_bytes_get_code(field_desc);
            generate_string_map_bytes_set_code(field_desc);
        } else if (value_type == IDL_TYPE_ENUM) {
            generate_string_map_enum_get_code(field_desc);
            generate_string_map_enum_set_code(field_desc);
        } else if (value_type == IDL_TYPE_MESSAGE || value_type == IDL_TYPE_UNION) {
            generate_string_map_nested_get_code(field_desc);
            generate_string_map_nested_set_code(field_desc);
        }
    }
}

void CppMsgProcessor::generate_scalar_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name + "(" +
                     generate_cpptype_string(field_desc->get_type()) + " value);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name + "(" +
                     generate_cpptype_string(field_desc->get_type()) + " value)\n" +
                     "{\n" +
                     generate_field_checker(field_desc, "false") +
                     "    this->m_this.m_" + field_name + " = value;\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_string_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string rst_dst = "rst + OBJECT_OFFSET";
    string set_size = "set_size";
    string set_str_src = "set_string.c_str()";
    string str_dst = "str_addr";
    string str_size = "str_size";
    string cpy_size = "cpy_size";
    string set_str = "set_string";

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, const std::string& set_string);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name +
                     "(Flowbuffer *fb, const std::string& set_string)\n" +
                     "{\n" +
                     generate_field_checker(field_desc, "false") +
                     "    uint32_t set_size = set_string.size();\n" +
                     "    if (set_size > UINT32_MAX - STRING_PADDING) {\n" +
                     "        return false;\n" +
                     "    }\n" +
                     "    if (this->m_this.m_" + field_name + " == 0) {\n" +
                     "        uint8_t *rst = (uint8_t *)fb->fb_alloc(set_size + STRING_PADDING);\n" +
                     "        if (rst == nullptr) {\n" +
                     "            return false;\n" +
                     "        }\n" +
                     "        this->m_this.m_" + field_name + " = fb->calc_offset(rst);\n" +
                     CppCommon::generate_memcpy_code(8, rst_dst, set_size, set_str_src, set_size, "false") +
                     "        *(uint32_t *)rst = set_size + 1;\n" +
                     "    } else {\n" +
                     "        uint32_t str_size = *this->calc_addr<uint32_t *>(this->m_this.m_" + field_name + ");\n" +
                     "        if (str_size == 0) {\n" +
                     "            return false;\n" +
                     "        }\n" +
                     "        uint32_t cpy_size = str_size - 1 > set_size ? set_size : str_size - 1;\n" +
                     "        uint8_t *str_addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name +
                     " + OBJECT_OFFSET);\n" +
                     CppCommon::generate_memcpy_code(8, str_dst, str_size, set_str_src, cpy_size, "false") +
                     "        *(uint8_t *)(str_addr + cpy_size) = 0;\n" +
                     "        *(uint32_t *)(str_addr - OBJECT_OFFSET) = cpy_size + 1;\n" +
                     "    }\n" +
                     "    return true;\n" +
                     "}\n\n";

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, const char *set_string);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name +
                     "(Flowbuffer *fb, const char *set_string)\n" +
                     "{\n" +
                     generate_field_checker(field_desc, "false") +
                     "    if (set_string != nullptr && strlen(set_string) > UINT32_MAX - STRING_PADDING) {\n" +
                     "        return false;\n" +
                     "    }\n" +
                     "    uint32_t set_size = 0;\n" +
                     "    if (this->m_this.m_" + field_name + " == 0) {\n" +
                     "        if (set_string == nullptr) {\n" +
                     "            return true;\n" +
                     "        }\n" +
                     "        set_size = strlen(set_string);\n" +
                     "        uint8_t *rst = (uint8_t *)fb->fb_alloc(set_size + STRING_PADDING);\n" +
                     "        if (rst == nullptr) {\n" +
                     "            return false;\n" +
                     "        }\n" +
                     "        this->m_this.m_" + field_name + " = fb->calc_offset(rst);\n" +
                     CppCommon::generate_memcpy_code(8, rst_dst, set_size, set_str, set_size, "false") +
                     "        *(uint32_t *)rst = set_size + 1;\n" +
                     "    } else {\n" +
                     "        uint8_t *str_addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name +
                     " + OBJECT_OFFSET);\n" +
                     "        if (set_string == nullptr) {\n" +
                     "            *(uint32_t *)(str_addr - OBJECT_OFFSET) = 0;\n" +
                     "            return true;\n" +
                     "        }\n" +
                     "        set_size = strlen(set_string);\n" +
                     "        uint32_t str_size = *this->calc_addr<uint32_t *>(this->m_this.m_" + field_name + ");\n" +
                     "        if (str_size == 0) {\n" +
                     "            return false;\n" +
                     "        }\n" +
                     "        uint32_t cpy_size = str_size - 1 > set_size ? set_size : str_size - 1;\n" +
                     CppCommon::generate_memcpy_code(8, str_dst, str_size, set_str, cpy_size, "false") +
                     "        *(uint8_t *)(str_addr + cpy_size) = 0;\n" +
                     "        *(uint32_t *)(str_addr - OBJECT_OFFSET) = cpy_size + 1;\n" +
                     "    }\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_bytes_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    std::string field_name = get_lower_fieldname(field_desc);
    string addr_dst = "addr + OBJECT_OFFSET";
    string filed_len = field_name + "_length";
    string src = field_name + "_content";
    string origin = "origin_addr + OBJECT_OFFSET";
    string origin_len = "origin_len";

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, uint8_t *" + field_name + "_content, uint32_t " + field_name + "_length);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name +
                     "(Flowbuffer *fb, uint8_t *" + field_name + "_content, uint32_t " + field_name + "_length)\n" +
                     "{\n" +
                     generate_field_checker(field_desc, "false") +
                     "    if (" + field_name + "_length > UINT32_MAX - OBJECT_OFFSET) {\n" +
                     "        return false;\n" +
                     "    }\n" +
                     "    if (" + field_name + "_content == nullptr) {\n" +
                     "        return true;\n" +
                     "    }\n" +
                     "    if (this->m_this.m_" + field_name + " == 0) {\n" +
                     "        uint8_t *addr = (uint8_t *)fb->fb_alloc(" + field_name + "_length + OBJECT_OFFSET);\n" +
                     "        if (addr == nullptr) {\n" +
                     "            return false;\n" +
                     "        }\n" +
                     "        this->m_this.m_" + field_name + " = fb->calc_offset(addr);\n" +
                     CppCommon::generate_memcpy_code(8, addr_dst, filed_len, src, filed_len, "false") +
                     "        *(uint32_t *)addr = " + field_name + "_length;\n" +
                     "    } else {\n" +
                     "        uint8_t *origin_addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name + ");\n" +
                     "        uint32_t origin_len = *(uint32_t *)origin_addr;\n" +
                     "        uint32_t cpy_len = origin_len > " + field_name + "_length ? " + field_name +
                     "_length : origin_len;\n" +
                     CppCommon::generate_memcpy_code(8, origin, origin_len, src, "cpy_len", "false") +
                     "        *(uint32_t *)origin_addr = cpy_len;\n" +
                     "    }\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_enum_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string variable_type = CppCommon::get_variable_type(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" +
                     field_name + "(" + variable_type + " value);\n";
    m_impl_string += "bool " + m_object_name +"::set_" + field_name + "(" + variable_type + " value)\n" +
                     "{\n" +
                     generate_field_checker(field_desc, "false") +
                     "    this->m_this.m_" + field_name + "= value;\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_array_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();
    string array_type = generate_cpptype_string(field_desc->get_type());
    string array_size = to_string(field_desc->get_array_size());
    string dst = "&this->m_this.m_" + field_name;

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" +
        field_name + "(uint32_t idx, " + array_type + " value);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name + "(uint32_t idx, " + array_type + " value)" +
        "{\n" +
        "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || idx >= " + array_size + ") {\n" +
        "        return false;\n" +
        "    }\n" +
        "    this->m_this.m_" + field_name + "[idx] = value;\n" +
        "    return true;\n" +
        "}\n\n";

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" +
        field_name + "(" + array_type + " *" + field_name + "_arr, uint32_t " + field_name + "_size);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name +
        "(" + array_type +" *arr, uint32_t " + field_name + "_size)" +
        "{\n" +
        "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || arr == nullptr || " +
        field_name + "_size > " + array_size + ") {\n" +
        "        return false;\n" +
        "    }\n" +
        "    uint32_t src_size = " + field_name + "_size" + " * sizeof(" + array_type + ");\n" +
        CppCommon::generate_memcpy_code(4, dst, "src_size", "arr", "src_size", "false") +
        "    return true;\n" +
        "}\n\n";
}

void CppMsgProcessor::generate_nested_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string variable_type = CppCommon::get_variable_type(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(" + variable_type + " *" + field_name + ");\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name + "(" +
                     variable_type + " *" + field_name + ")\n" +
                     "{\n" +
                     generate_field_checker(field_desc, "false") +
                     "    this->m_this.m_" + field_name + " = " +
                     field_name + " == nullptr ? 0 : " + field_name + "->get_self();\n" +
                     "    return true;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_oneof_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    generate_nested_set_code(field_desc);
}

void CppMsgProcessor::common_vector_set_generated_code(const shared_ptr<const FieldDesc>& field_desc,
    const string &type, const string &set_code, const string &reset_code)
{
    string field_name = get_lower_fieldname(field_desc);
    m_impl_string +=
        generate_field_checker(field_desc, "false") +
        "    if (vec.empty()) {\n" +
        "        return true;\n" +
        "    }\n" +
        "    uint32_t set_size = vec.size();\n" +
        "    if (set_size > (UINT32_MAX - OBJECT_OFFSET) / sizeof(" + type + ")) {\n" +
        "        return false;\n" +
        "    }\n" +
        "    if (this->m_this.m_" + field_name + " == 0) {\n" +
        "        uint8_t *addr = (uint8_t *)fb->fb_alloc(set_size * sizeof(" + type +
        ") + OBJECT_OFFSET);\n" +
        "        if (addr == nullptr) {\n" +
        "            return false;\n" +
        "        }\n" +
        "        this->m_this.m_" + field_name + " = fb->calc_offset(addr);\n" +
        "        *(uint32_t *)addr = set_size;\n";
    m_impl_string += set_code;
    m_impl_string = m_impl_string +
        "    } else {\n" +
        "        uint8_t *origin_addr = this->calc_addr<uint8_t *>(this->m_this.m_" +
        field_name + ");\n" +
        "        uint32_t origin_len = *(uint32_t *)origin_addr;\n" +
        "        uint32_t cpy_len = origin_len > set_size ? set_size : origin_len;\n" +
        "        *(uint32_t *)origin_addr = cpy_len;\n";
    m_impl_string += reset_code;
    m_impl_string +=
        "    }\n";
}

void CppMsgProcessor::generate_deserialize_single_raw(std::string const& raw_field_name)
{
    m_impl_string += "    if (" + raw_field_name + ".len > 0) {\n" +
                     "        if (used_sge_size == sgl.sge[index].length) {\n" +
                     "            ++index;\n" +
                     "            used_sge_size = 0;\n" +
                     "            if (index >= sgl.sge_num) {\n" +
                     "                return false;\n" +
                     "            }\n" +
                     "        }\n" +
                     "        if (!deserialize_single_raw(sgl.sge[index], " + raw_field_name +", used_sge_size)) {\n" +
                     "            return false;\n" +
                     "        }\n" +
                     "    }\n";
}

void CppMsgProcessor::generate_single_raw_release_function(const shared_ptr<const FieldDesc>& field_desc)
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

void CppMsgProcessor::generate_repeated_raw_release_function(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    auto type = field_desc->get_type();
    if (type == IDL_TYPE_RAWDATA) {
        m_impl_string += "    auto _" + field_name + " = " + field_name + "();\n" +
            "    uint32_t " + field_name + "_size = _" + field_name + ".size();\n" +
            "    for (uint32_t i = 0; i < " + field_name + "_size; ++i) {\n" +
            "        Raw& _raw = _" + field_name + "[i];\n" +
            "        release_raw(_raw, freed_addr);\n" +
            "    }\n";
    } else if (type == IDL_TYPE_MESSAGE) {
        std::shared_ptr<MessageDesc> msg_desc = m_file->lookup_message(field_desc->is_import(),
            field_desc->get_defined_filename(), field_desc->get_definedname());
        if (msg_desc->has_raw()) {
            generate_repeated_nested_raw_release(field_name);
        }
    } else if (type == IDL_TYPE_UNION) {
        std::shared_ptr<OneofDesc> oneof_desc = m_file->lookup_oneof(field_desc->is_import(),
            field_desc->get_defined_filename(), field_desc->get_definedname());
        if (oneof_desc->has_raw()) {
            generate_repeated_nested_raw_release(field_name);
        }
    }
}

void CppMsgProcessor::generate_scalar_vector_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string type = generate_cpptype_string(field_desc->get_type());
    string field_name = get_lower_fieldname(field_desc);
    string bool_vec_set = R"(
        for (uint32_t i = 0; i < set_size; ++i) {
            *(uint8_t *)(addr + OBJECT_OFFSET + i * sizeof(uint8_t)) = vec[i];
        }
)";
    string bool_vec_reset = R"(
        for (uint32_t i = 0; i < cpy_len; ++i) {
            *(uint8_t *)(origin_addr + OBJECT_OFFSET + i * sizeof(uint8_t)) = vec[i];
        }
)";

    string dst = "addr + OBJECT_OFFSET";
    string src = "&vec[0]";
    string len = "set_size * sizeof(" + type + ")";
    string not_bool_vec_set = CppCommon::generate_memcpy_code(8, dst, len, src, len, "false");

    dst = "origin_addr + OBJECT_OFFSET";
    len = "cpy_len * sizeof(" + type + ")";
    string not_bool_vec_reset = CppCommon::generate_memcpy_code(8, dst, len, src, len, "false");

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, const std::vector<" + type + ">& vec);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name +
                     "(Flowbuffer *fb, const std::vector<" + type + ">& vec)\n" +
                     "{\n";

    string set_code = type == "bool" ? bool_vec_set : not_bool_vec_set;
    string reset_code = type == "bool" ? bool_vec_reset : not_bool_vec_reset;
    common_vector_set_generated_code(field_desc, type, set_code, reset_code);
    m_impl_string += "    return true;\n}\n\n";

    generator_size_code(field_desc);
}

void CppMsgProcessor::generate_string_vector_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, const std::vector<std::string>& vec);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name +
                     "(Flowbuffer *fb, const std::vector<std::string>& vec)\n" +
                     "{\n";

    string dst = "str_addr + OBJECT_OFFSET";
    string src = "vec[i].c_str()";
    string vec_size = "vec[i].size()";
    string set_code = R"(
        for (uint32_t i = 0; i < set_size; ++i) {
            if (vec[i].size() > UINT32_MAX - STRING_PADDING) {
                return false;
            }
            uint8_t *str_addr = (uint8_t *)fb->fb_alloc(vec[i].size() + STRING_PADDING);
            if (str_addr == nullptr) {
                return false;
            }
            *(uint32_t *)(addr + OBJECT_OFFSET + i * sizeof(uint32_t)) = fb->calc_offset(str_addr);
)" +
            CppCommon::generate_memcpy_code(12, dst, vec_size, src, vec_size, "false") +
            R"(            *(uint8_t *)(str_addr + OBJECT_OFFSET + vec[i].size()) = 0;
            *(uint32_t *)str_addr = vec[i].size() + 1;
        }
)";

    string cpy_len = "str_cpy_len";
    string origin_dst = "origin_str_addr + OBJECT_OFFSET";
    string reset_code = R"(
        for (uint32_t i = 0; i < cpy_len; ++i) {
            uint32_t origin_str_offset = *(uint32_t *)(origin_addr + OBJECT_OFFSET + i * sizeof(uint32_t));
            if (vec[i].size() > UINT32_MAX - STRING_PADDING) {
                return false;
            }
            if (origin_str_offset == 0) {
                uint8_t *str_addr = (uint8_t *)fb->fb_alloc(vec[i].size() + STRING_PADDING);
                if (str_addr == nullptr) {
                    return false;
                }
                *(uint32_t *)(origin_addr + OBJECT_OFFSET + i * sizeof(uint32_t)) = fb->calc_offset(str_addr);
)" +
                CppCommon::generate_memcpy_code(16, dst, vec_size, src, vec_size, "false") +
                R"(                *(uint8_t *)(str_addr + OBJECT_OFFSET + vec[i].size()) = 0;
                *(uint32_t *)str_addr = vec[i].size() + 1;
            } else {
                uint32_t buffer_size = this->flowbuffer_size();
                if (origin_str_offset > buffer_size) {
                    return false;
                }
                uint8_t *origin_str_addr = this->calc_addr<uint8_t *>(origin_str_offset);
                uint32_t origin_str_len = *(uint32_t *)origin_str_addr;
                if (origin_str_len == 0) {
                    return false;
                }
                uint32_t str_cpy_len = origin_str_len - 1 > vec[i].size() ? vec[i].size() : origin_str_len - 1;
)" +
                CppCommon::generate_memcpy_code(16, origin_dst, cpy_len, src, cpy_len, "false") +
            R"(                *(uint8_t *)(origin_str_addr + str_cpy_len + OBJECT_OFFSET) = 0;
                *(uint32_t *)origin_str_addr = str_cpy_len + 1;
            }
        }
)";
    common_vector_set_generated_code(field_desc, "uint32_t", set_code, reset_code);
    m_impl_string += "    return true;\n}\n\n";

    generator_size_code(field_desc);
}

void CppMsgProcessor::generate_bytes_vector_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, const std::vector<std::pair<uint8_t *, uint32_t>>& vec);\n";
    m_impl_string += "bool " +  m_object_name + "::set_" + field_name +
                     "(Flowbuffer *fb, const std::vector<std::pair<uint8_t *, uint32_t>>& vec)\n" +
                     "{\n";

    string dst = "content_addr + OBJECT_OFFSET";
    string src = "vec[i].first";
    string len = "length";
    string set_code = R"(
        for (uint32_t i = 0; i < set_size; ++i) {
            if (vec[i].first == nullptr) {
                continue;
            }
            uint32_t length = vec[i].second;
            if (length > UINT32_MAX - OBJECT_OFFSET) {
                return false;
            }
            uint8_t *content_addr = (uint8_t *)fb->fb_alloc(length + OBJECT_OFFSET);
            if (content_addr == nullptr) {
                return false;
            }
            *(uint32_t *)content_addr = length;
)" +
            CppCommon::generate_memcpy_code(12, dst, len, src, len, "false") +
            R"(            *(uint32_t *)(addr + OBJECT_OFFSET + i * sizeof(uint32_t)) = fb->calc_offset(content_addr);
        }
)";

    dst = "new_addr + OBJECT_OFFSET";
    src = "content";
    string origin_dst = "origin_content_addr + OBJECT_OFFSET";
    string origin_len = "origin_length";
    string cpy_len = "cpy_length";
    string clear_dst = "origin_content_addr + OBJECT_OFFSET + cpy_length";
    string clear_len = "origin_length - cpy_length";
    string reset_code = R"(
        for (uint32_t i = 0; i < cpy_len; ++i) {
            uint32_t length = vec[i].second;
            uint8_t *content = vec[i].first;
            uint32_t origin_content_offset = *(uint32_t *)(origin_addr + OBJECT_OFFSET + i * sizeof(uint32_t));
            if (length > UINT32_MAX - OBJECT_OFFSET) {
                return false;
            }
            if (origin_content_offset == 0) {
                if (content == nullptr) {
                    continue;
                }
                uint8_t *new_addr = (uint8_t *)fb->fb_alloc(length + OBJECT_OFFSET);
                if (new_addr == nullptr) {
                    return false;
                }
                *(uint32_t *)new_addr = length;
                *(uint32_t *)(origin_addr + OBJECT_OFFSET + i * sizeof(uint32_t)) = fb->calc_offset(new_addr);
)" +
                CppCommon::generate_memcpy_code(16, dst, len, src, len, "false") +
            R"(            } else {
                uint32_t buffer_size = this->flowbuffer_size();
                if (origin_content_offset > buffer_size) {
                    return false;
                }
                uint8_t *origin_content_addr = this->calc_addr<uint8_t *>(origin_content_offset);
                if (content == nullptr) {
                    *(uint32_t *)origin_content_addr = 0;
                    continue;
                }
                uint32_t origin_length = *(uint32_t *)origin_content_addr;
                uint32_t cpy_length = length > origin_length ? origin_length : length;
)" +
                CppCommon::generate_memcpy_code(16, origin_dst, origin_len, src, cpy_len, "false") +
                R"(                *(uint32_t *)origin_content_addr = cpy_length;
                if (cpy_length < origin_length) {
)" +
                CppCommon::generate_memset_code(20, clear_dst, clear_len, "0", clear_len, "false") +
                R"(                }
            }
        }
)";
    common_vector_set_generated_code(field_desc, "uint32_t", set_code, reset_code);
    m_impl_string += "    return true;\n}\n\n";

    generator_size_code(field_desc);
}

void CppMsgProcessor::generate_message_vector_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string variable_type = CppCommon::get_variable_type(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, const std::vector<" + variable_type + " *>& vec);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name +
                     "(Flowbuffer *fb, const std::vector<" + variable_type + " *>& vec)\n" +
                     "{\n";

    string set_code = R"(
        for (uint32_t i = 0; i < set_size; ++i) {
            if (vec[i] == nullptr) {
                continue;
            }
            *(uint32_t *)(addr + OBJECT_OFFSET + i * sizeof(uint32_t)) = vec[i]->get_self();
        }
)";

    string reset_code = R"(
        for (uint32_t i = 0; i < cpy_len; ++i) {
            if (vec[i] == nullptr) {
                *(uint32_t *)(origin_addr + OBJECT_OFFSET + i * sizeof(uint32_t)) = 0;
            } else {
                *(uint32_t *)(origin_addr + OBJECT_OFFSET + i * sizeof(uint32_t)) = vec[i]->get_self();
            }
        }
)";

    common_vector_set_generated_code(field_desc, "uint32_t", set_code, reset_code);
    m_impl_string += "    return true;\n}\n\n";

    generator_size_code(field_desc);
}

void CppMsgProcessor::generate_oneof_vector_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    generate_message_vector_set_code(field_desc);
}

void CppMsgProcessor::generate_rawdata_set_code(const std::shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) +
        "bool set_" + field_name + "(const Raw &_raw);\n";
    m_impl_string += "bool " + m_object_name + "::set_" +
        field_name + "(const Raw &_raw)\n" +
        "{\n" +
        generate_field_checker(field_desc, "false") +
        "    RawData *_rawdata = &m_this.m_" + field_name + ";\n";

    m_impl_string += "    _rawdata->flag = 0;\n";
    m_impl_string += "\n";
    m_impl_string += "    if (_raw.is_fd == 1) {\n";
    m_impl_string += "        _rawdata->fd = _raw.fd;\n";
    m_impl_string += "        _rawdata->size = _raw.size;\n";
    m_impl_string += "        _rawdata->is_fd = _raw.is_fd;\n";
    m_impl_string += "    } else {\n";
    m_impl_string += "        _rawdata->len = _raw.len;\n";
    m_impl_string += "        _rawdata->is_stream = _raw.is_stream;\n";
    m_impl_string += "        _rawdata->is_reserved = _raw.is_reserved;\n";
    m_impl_string += "        _rawdata->is_rendezvoused = _raw.is_rendezvoused;\n";
    m_impl_string += "    }\n";
    m_impl_string += "\n";
    m_impl_string += "    if (_raw.ptr == 0 || _raw.len == 0) {\n";
    m_impl_string += "        _rawdata->len = 0;\n";
    m_impl_string += "        _rawdata->ptr = 0;\n";
    m_impl_string += "    } else {\n";
    m_impl_string += "        _rawdata->ptr = _raw.ptr;\n";
    m_impl_string += "    }\n";
    m_impl_string += "\n";
    m_impl_string += "    return true;\n";
    m_impl_string += "}\n";
}

void CppMsgProcessor::generator_size_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();

    m_head_string += generate_deprecated_attribute(field_desc) + "uint32_t " + field_name + "_size() const;\n";
    m_impl_string += "uint32_t " + m_object_name + "::" + field_name + "_size() const\n" +
                     "{\n" +
                     "    uint32_t buffer_size = flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", "+ field_size + ") || " +
                     "is_field_overflow(" + field_offset + ", "+ field_size + ", buffer_size) ||\n" +
                     "        m_this.m_" + field_name + " == 0 ||\n" +
                     "        is_handle_overflow(m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
                     "        return 0;\n" +
                     "    }\n" +
                     "    return *calc_addr<uint32_t *>(m_this.m_" + field_name + ");\n" +
                     "}\n\n";
}

string CppMsgProcessor::generate_map_alloc_code(const string &store_kname,
                                                const string &store_vname, const string &field_name) const
{
    return string("    uint32_t set_size = set_map.size();\n") +
           "    if (set_size == 0) {\n" +
           "        return false;\n" +
           "    }\n" +
           "    uint32_t element_size = sizeof(" + store_kname + ") + sizeof(" + store_vname + ");\n" +
           "    if (set_size > (UINT32_MAX - OBJECT_OFFSET) / element_size) {\n" +
           "        return false;\n" +
           "    }\n" +
           "    uint8_t *addr = (uint8_t *)fb->fb_alloc(set_size * element_size + OBJECT_OFFSET);\n" +
           "    if (addr == nullptr) {\n" +
           "        return false;\n" +
           "    }\n" +
           "    this->m_this.m_" + field_name + " = fb->calc_offset(addr);\n" +
           "    *(uint32_t *)addr = set_size;\n";
}

void CppMsgProcessor::generate_scalar_map_scalar_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    string key_name = generate_cpptype_string(map_desc->get_key_type());
    string value_name = generate_cpptype_string(map_desc->get_value_type());
    string store_kname = (key_name == "bool") ? "uint8_t" : key_name;
    string store_vname = (value_name == "bool") ? "uint8_t" : value_name;

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, const std::map<" + key_name + ", " + value_name + ">& set_map);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name +
                     "(Flowbuffer *fb, const std::map<" + key_name + ", " + value_name + ">& set_map)\n" +
                     "{\n" +
                     generate_field_checker(field_desc, "false") +
                     generate_map_alloc_code(store_kname, store_vname, field_name) +
                     "    uint32_t copy_cnt = 0;\n" +
                     "    for (auto i = set_map.begin(); i != set_map.end(); ++i, copy_cnt++) {\n" +
                     "        uint32_t key_offset = OBJECT_OFFSET + copy_cnt * element_size;\n" +
                     "        uint32_t value_offset = key_offset + sizeof(" + store_kname + ");\n" +
                     "        *(" + store_kname + " *)(addr + key_offset) = i->first;\n" +
                     "        *(" + store_vname + " *)(addr + value_offset) = i->second;\n" +
                     "    }\n" +
                     "    return true;\n" +
                     "}\n\n";

    generator_size_code(field_desc);
}

void CppMsgProcessor::generate_scalar_map_string_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    string key_name = generate_cpptype_string(map_desc->get_key_type());
    string store_kname = (key_name == "bool") ? "uint8_t" : key_name;
    string store_vname = "handle";
    string dst = "value_addr + OBJECT_OFFSET";
    string src = "i->second.c_str()";
    string len = "i->second.size()";

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, const std::map<" + key_name + ", std::string>& set_map);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name +
                     "(Flowbuffer *fb, const std::map<" + key_name + ", std::string>& set_map)\n{\n" +
                     generate_field_checker(field_desc, "false") +
                     generate_map_alloc_code(store_kname, store_vname, field_name) +
                     "    uint32_t copy_cnt = 0;\n" +
                     "    for (auto i = set_map.begin(); i != set_map.end(); ++i, copy_cnt++) {\n" +
                     "        if (i->second.size() > UINT32_MAX - STRING_PADDING) {\n" +
                     "            return false;\n" +
                     "        }\n" +
                     "        uint32_t key_offset = OBJECT_OFFSET + copy_cnt * element_size;\n" +
                     "        uint32_t value_offset =  key_offset + sizeof(" + store_kname + ");\n" +
                     "        if (i->second.size() == 0) {\n" +
                     "            *(" + store_kname + " *)(addr + key_offset) = i->first;\n" +
                     "            *(" + store_vname + " *)(addr + value_offset) = 0;\n" +
                     "            continue;\n" +
                     "        }\n" +
                     "        uint8_t *value_addr = (uint8_t *)fb->fb_alloc(i->second.size() + STRING_PADDING);\n" +
                     "        if (value_addr == nullptr) {\n" +
                     "            return false;\n" +
                     "        }\n" +
                     CppCommon::generate_memcpy_code(8, dst, len, src, len, "false") +
                     "        *(uint8_t *)(value_addr + OBJECT_OFFSET + i->second.size()) = 0;\n" +
                     "        *(uint32_t *)value_addr = i->second.size() + 1;\n" +
                     "        *(" + store_kname + " *)(addr + key_offset) = i->first;\n" +
                     "        *(" + store_vname + " *)(addr + value_offset) = fb->calc_offset(value_addr);\n" +
                     "    }\n" +
                     "    return true;\n" +
                     "}\n\n";

    generator_size_code(field_desc);
}

void CppMsgProcessor::generate_scalar_map_bytes_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    string key_name = generate_cpptype_string(map_desc->get_key_type());
    string store_kname = (key_name == "bool") ? "uint8_t" : key_name;
    string store_vname = "handle";
    string dst = "value_addr + OBJECT_OFFSET";
    string src = "i->second.first";
    string len = "i->second.second";

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, const std::map<" + key_name + ", std::pair<uint8_t *, uint32_t>>& set_map);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name + "(Flowbuffer *fb, const std::map<" +
                     key_name + ", std::pair<uint8_t *, uint32_t>>& set_map)\n{\n" +
                     generate_field_checker(field_desc, "false") +
                     generate_map_alloc_code(store_kname, store_vname, field_name) +
                     "    uint32_t copy_cnt = 0;\n" +
                     "    for (auto i = set_map.begin(); i != set_map.end(); ++i, copy_cnt++) {\n" +
                     "        if (i->second.second > UINT32_MAX - OBJECT_OFFSET) {\n" +
                     "            return false;\n" +
                     "        }\n" +
                     "        uint32_t key_offset = OBJECT_OFFSET + copy_cnt * element_size;\n" +
                     "        uint32_t value_offset = key_offset + sizeof(" + store_kname + ");\n" +
                     "        if (i->second.first == nullptr || i->second.second == 0) {\n" +
                     "            *(" + store_kname + " *)(addr + key_offset) = i->first;"
                     "            *(" + store_vname + " *)(addr + value_offset) = 0;"
                     "            continue;\n" +
                     "        }\n"
                     "        uint8_t *value_addr = (uint8_t *)fb->fb_alloc(i->second.second + OBJECT_OFFSET);\n" +
                     "        if (value_addr == nullptr) {\n" +
                     "            return false;\n" +
                     "        }\n" +
                     CppCommon::generate_memcpy_code(8, dst, len, src, len, "false") +
                     "        *(uint32_t *)value_addr = i->second.second;\n" +
                     "        *(" + store_kname + " *)(addr + key_offset) = i->first;\n" +
                     "        *(" + store_vname + " *)(addr + value_offset) = fb->calc_offset(value_addr);\n" +
                     "    }\n" +
                     "    return true;\n" +
                     "}\n\n";

    generator_size_code(field_desc);
}

void CppMsgProcessor::generate_scalar_map_enum_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    string key_name = generate_cpptype_string(map_desc->get_key_type());
    string value_name = CppCommon::get_variable_type(map_desc);
    string store_kname = (key_name == "bool") ? "uint8_t" : key_name;
    string store_vname = "int32_t";

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, const std::map<" + key_name + ", " + value_name + ">& set_map);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name +
                     "(Flowbuffer *fb, const std::map<" + key_name + ", " + value_name + ">& set_map)\n" +
                     "{\n" +
                     generate_field_checker(field_desc, "false") +
                     generate_map_alloc_code(store_kname, store_vname, field_name) +
                     "    uint32_t copy_cnt = 0;\n" +
                     "    for (auto i = set_map.begin(); i != set_map.end(); ++i, copy_cnt++) {\n" +
                     "        uint32_t key_offset = OBJECT_OFFSET + copy_cnt * element_size;\n" +
                     "        uint32_t value_offset = key_offset + sizeof(" + store_kname + ");\n" +
                     "        *(" + store_kname + " *)(addr + key_offset) = i->first;\n" +
                     "        *(" + store_vname + " *)(addr + value_offset) = i->second;\n" +
                     "    }\n" +
                     "    return true;\n" +
                     "}\n\n";

    generator_size_code(field_desc);
}

void CppMsgProcessor::generate_scalar_map_nested_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    string key_name = generate_cpptype_string(map_desc->get_key_type());
    string value_name = CppCommon::get_variable_type(map_desc);
    string store_kname = (key_name == "bool") ? "uint8_t" : key_name;
    string store_vname = "handle";

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, const std::map<" + key_name + ", " + value_name + " *>& set_map);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name +
                     "(Flowbuffer *fb, const std::map<" + key_name + ", " + value_name + " *>& set_map)\n" +
                     "{\n" +
                     generate_field_checker(field_desc, "false") +
                     generate_map_alloc_code(store_kname, store_vname, field_name) +
                     "    uint32_t copy_cnt = 0;\n" +
                     "    for (auto i = set_map.begin(); i != set_map.end(); ++i, copy_cnt++) {\n" +
                     "        uint32_t key_offset = OBJECT_OFFSET + copy_cnt * element_size;\n" +
                     "        uint32_t value_offset = key_offset + sizeof(" + store_kname + ");\n" +
                     "        *(" + store_kname + " *)(addr + key_offset) = i->first;\n" +
                     "        if (i->second == nullptr) {\n" +
                     "            *(" + store_vname + " *)(addr + value_offset) = 0;"
                     "            continue;\n" +
                     "        }\n"
                     "        *(" + store_vname + " *)(addr + value_offset) = i->second->get_self();\n" +
                     "    }\n" +
                     "    return true;\n" +
                     "}\n\n";

    generator_size_code(field_desc);
}

string CppMsgProcessor::generate_string_map_set_key_gen_code() const
{
    string dst = "key_addr + OBJECT_OFFSET";
    string src = "i->first.c_str()";
    string len = "key_size";
    string gen_code = R"(        uint32_t key_size = i->first.size();
        if (key_size > UINT32_MAX - STRING_PADDING) {
            return false;
        }
        uint32_t key_handle = 0;
        if (key_size != 0) {
            uint8_t *key_addr = (uint8_t *)fb->fb_alloc(key_size + STRING_PADDING);
            if (key_addr == nullptr) {
                return false;
            }
)" +
            CppCommon::generate_memcpy_code(12, dst, len, src, len, "false") +
            R"(            *(uint8_t *)(key_addr + OBJECT_OFFSET + key_size) = 0;
            *(uint32_t *)key_addr = key_size + 1;
            key_handle = fb->calc_offset(key_addr);
        }
)";

    return gen_code;
}

void CppMsgProcessor::generate_string_map_scalar_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    string value_name = generate_cpptype_string(map_desc->get_value_type());
    string store_kname = "handle";
    string store_vname = (value_name == "bool") ? "uint8_t" : value_name;
    string dst = "key_addr + OBJECT_OFFSET";
    string src = "i->first.c_str()";
    string len = "i->first.size()";

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, const std::map<std::string" + ", " + value_name + ">& set_map);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name +
                     "(Flowbuffer *fb, const std::map<std::string" + ", " + value_name + ">& set_map)\n{\n" +
                     generate_field_checker(field_desc, "false") +
                     generate_map_alloc_code(store_kname, store_vname, field_name) +
                     "    uint32_t copy_cnt = 0;\n" +
                     "    for (auto i = set_map.begin(); i != set_map.end(); ++i, copy_cnt++) {\n" +
                     "        if (i->first.size() > UINT32_MAX - STRING_PADDING) {\n" +
                     "            return false;\n" +
                     "        }\n" +
                     "        uint32_t key_offset = OBJECT_OFFSET + copy_cnt * element_size;\n" +
                     "        uint32_t value_offset = key_offset + sizeof(" + store_kname + ");\n" +
                     "        if (i->first.size() == 0) {\n" +
                     "            *(" + store_kname + " *)(addr + key_offset) = 0;\n" +
                     "            *(" + store_vname + " *)(addr + value_offset) = i->second;\n" +
                     "            continue;\n" +
                     "        }\n" +
                     "        uint8_t *key_addr = (uint8_t *)fb->fb_alloc(i->first.size() + STRING_PADDING);\n" +
                     "        if (key_addr == nullptr) {\n" +
                     "            return false;\n" +
                     "        }\n" +
                     CppCommon::generate_memcpy_code(8, dst, len, src, len, "false") +
                     "        *(uint8_t *)(key_addr + OBJECT_OFFSET + i->first.size()) = 0;\n" +
                     "        *(uint32_t *)key_addr = i->first.size() + 1;\n" +
                     "        *(" + store_kname + " *)(addr + key_offset) = fb->calc_offset(key_addr);\n" +
                     "        *(" + store_vname + " *)(addr + value_offset) = i->second;\n" +
                     "    }\n" +
                     "    return true;\n" +
                     "}\n\n";

    generator_size_code(field_desc);
}

void CppMsgProcessor::generate_string_map_string_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string store_kname = "handle";
    string store_vname = "handle";
    string dst = "value_addr + OBJECT_OFFSET";
    string src = "i->second.c_str()";
    string len = "value_size";
    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, const std::map<std::string, std::string>& set_map);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name +
                     "(Flowbuffer *fb, const std::map<std::string, std::string>& set_map)\n" +
                     "{\n" +
                     generate_field_checker(field_desc, "false") +
                     generate_map_alloc_code(store_kname, store_vname, field_name) +
                     "    uint32_t copy_cnt = 0;\n" +
                     "    for (auto i = set_map.begin(); i != set_map.end(); ++i, copy_cnt++) {\n" +
                     "        if (i->second.size() > UINT32_MAX - STRING_PADDING) {\n" +
                     "            return false;\n" +
                     "        }\n" +
                     "        uint32_t key_offset = OBJECT_OFFSET + copy_cnt * element_size;\n" +
                     "        uint32_t value_offset = key_offset + sizeof(" + store_kname + ");\n" +
                     generate_string_map_set_key_gen_code() +
                     "        uint32_t value_size = i->second.size();\n" +
                     "        uint32_t value_handle = 0;\n" +
                     "        if (i->second.size() != 0) {\n" +
                     "            uint8_t *value_addr = (uint8_t *)fb->fb_alloc(value_size + STRING_PADDING);\n" +
                     "            if (value_addr == nullptr) {\n" +
                     "                return false;\n" +
                     "            }\n" +
                     CppCommon::generate_memcpy_code(12, dst, len, src, len, "false") +
                     "            *(uint32_t *)value_addr = value_size + 1;\n" +
                     "            value_handle = fb->calc_offset(value_addr);\n" +
                     "        }\n" +
                     "        *(" + store_kname + " *)(addr + key_offset) = key_handle;\n" +
                     "        *(" + store_vname + " *)(addr + value_offset) = value_handle;\n" +
                     "    }\n" +
                     "    return true;\n" +
                     "}\n\n";

    generator_size_code(field_desc);
}

void CppMsgProcessor::generate_string_map_bytes_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string store_kname = "handle";
    string store_vname = "handle";
    string dst = "value_addr + OBJECT_OFFSET";
    string src = "i->second.first";
    string len = "i->second.second";

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, const std::map<std::string" + ", std::pair<uint8_t *, uint32_t>>& set_map);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name + "(Flowbuffer *fb, const std::map<std::string" +
                     ", std::pair<uint8_t *, uint32_t>>& set_map)\n{\n" +
                     generate_field_checker(field_desc, "false") +
                     generate_map_alloc_code(store_kname, store_vname, field_name) +
                     "    uint32_t copy_cnt = 0;\n" +
                     "    for (auto i = set_map.begin(); i != set_map.end(); ++i, copy_cnt++) {\n" +
                     "        if (i->second.second > UINT32_MAX - OBJECT_OFFSET) {\n" +
                     "            return false;\n" +
                     "        }\n" +
                     "        uint32_t key_offset = OBJECT_OFFSET + copy_cnt * element_size;\n" +
                     "        uint32_t value_offset = key_offset + sizeof(" + store_kname + ");\n" +
                     generate_string_map_set_key_gen_code() +
                     "        if (i->second.first == nullptr || i->second.second == 0) {\n" +
                     "            *(" + store_kname + " *)(addr + key_offset) = key_handle;\n" +
                     "            *(" + store_vname + " *)(addr + value_offset) = 0;\n" +
                     "            continue;\n"
                     "        }\n" +
                     "        uint8_t *value_addr = (uint8_t *)fb->fb_alloc(i->second.second + OBJECT_OFFSET);\n" +
                     "        if (value_addr == nullptr) {\n" +
                     "            return false;\n" +
                     "        }\n" +
                     CppCommon::generate_memcpy_code(8, dst, len, src, len, "false") +
                     "        *(uint32_t *)value_addr = i->second.second;\n" +
                     "        *(" + store_kname + " *)(addr + key_offset) = key_handle;\n" +
                     "        *(" + store_vname + " *)(addr + value_offset) = fb->calc_offset(value_addr);\n" +
                     "    }\n" +
                     "    return true;\n" +
                     "}\n\n";

    generator_size_code(field_desc);
}

void CppMsgProcessor::generate_string_map_enum_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    string value_name = CppCommon::get_variable_type(map_desc);
    string store_kname = "handle";
    string store_vname = "int32_t";

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, const std::map<std::string" + ", " + value_name + ">& set_map);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name +
                     "(Flowbuffer *fb, const std::map<std::string" + ", " + value_name + ">& set_map)\n" +
                     "{\n" +
                     generate_field_checker(field_desc, "false") +
                     generate_map_alloc_code(store_kname, store_vname, field_name) +
                     "    uint32_t copy_cnt = 0;\n" +
                     "    for (auto i = set_map.begin(); i != set_map.end(); ++i, copy_cnt++) {\n" +
                     "        uint32_t key_offset = OBJECT_OFFSET + copy_cnt * element_size;\n" +
                     "        uint32_t value_offset = key_offset + sizeof(" + store_kname + ");\n" +
                     generate_string_map_set_key_gen_code() +
                     "        *(" + store_kname + " *)(addr + key_offset) = key_handle;\n" +
                     "        *(" + store_vname + " *)(addr + value_offset) = i->second;\n" +
                     "    }\n" +
                     "    return true;\n" +
                     "}\n\n";

    generator_size_code(field_desc);
}

void CppMsgProcessor::generate_string_map_nested_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    string value_name = CppCommon::get_variable_type(map_desc);
    string store_kname = "handle";
    string store_vname = "handle";

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
                     "(Flowbuffer *fb, const std::map<std::string" + ", " + value_name + "*>& set_map);\n";
    m_impl_string += "bool " + m_object_name + "::set_" + field_name +
                     "(Flowbuffer *fb, const std::map<std::string" + ", " + value_name + "*>& set_map)\n" +
                     "{\n" +
                     generate_field_checker(field_desc, "false") +
                     generate_map_alloc_code(store_kname, store_vname, field_name) +
                     "    uint32_t copy_cnt = 0;\n" +
                     "    for (auto i = set_map.begin(); i != set_map.end(); ++i, copy_cnt++) {\n" +
                     "        uint32_t key_offset = OBJECT_OFFSET + copy_cnt * element_size;\n" +
                     "        uint32_t value_offset = key_offset + sizeof(" + store_kname + ");\n" +
                     generate_string_map_set_key_gen_code() +
                     "        uint32_t value_handle = 0;\n" +
                     "        value_handle = (i->second == nullptr) ? 0 : i->second->get_self();\n" +
                     "        *(" + store_kname + " *)(addr + key_offset) = key_handle;\n" +
                     "        *(" + store_vname + " *)(addr + value_offset) = value_handle;\n" +
                     "    }\n" +
                     "    return true;\n" +
                     "}\n\n";

    generator_size_code(field_desc);
}

void CppMsgProcessor::generate_scalar_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string type_str = generate_cpptype_string(field_desc->get_type());
    string default_str = field_desc->get_default_value();
    generate_default_param_limit(field_desc, default_str);
    default_str = field_desc->has_default() ? default_str : "0";

    m_head_string += generate_deprecated_attribute(field_desc) + type_str +
                     " " + field_name + "() const;\n";
    m_impl_string += type_str +
        " " + m_object_name + "::" + field_name + "() const\n" +
        "{\n" +
        generate_field_checker(field_desc, default_str) +
        "    return this->m_this.m_" + field_name + ";\n" +
        "}\n\n";
}

void CppMsgProcessor::generate_string_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();
    string deprecated_attribute = generate_deprecated_attribute(field_desc);
    string defalult_s = field_desc->has_default() ? field_desc->get_default_value() : "";
    string defalult_c = (field_desc->has_default() && !field_desc->get_default_value().empty())
        ? ("(char *)\"" + field_desc->get_default_value() + "\"") : "nullptr";

    m_head_string += deprecated_attribute + "std::string " + field_name + "() const;\n";
    m_head_string += deprecated_attribute + "char *chars_" + field_name + "() const;\n";

    m_impl_string += "std::string " + m_object_name + "::" + field_name + "() const\n" +
                     "{\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", "+ field_size + ") ||" +
                     "is_field_overflow(" + field_offset + ", "+ field_size + ", buffer_size) ||\n" +
                     "        m_this.m_" + field_name +" == 0 ||\n" +
                     "        is_handle_overflow(m_this.m_" + field_name +", OBJECT_OFFSET, buffer_size) ||\n" +
                     "        is_string_overflow(m_this.m_" + field_name +", buffer_size)) {\n" +
                     "        return \"" + defalult_s + "\";\n" +
                     "    }\n" +
                     "    uint8_t *str_addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name +
                     " + OBJECT_OFFSET);\n" +
                     "    uint32_t str_size = *(uint32_t *)(str_addr - OBJECT_OFFSET);\n" +
                     "    return std::string((char *)str_addr, str_size - 1);\n" +
                     "}\n";

    m_impl_string += "char *" + m_object_name + "::chars_" + field_name + "() const\n" +
                     "{\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", "+ field_size + ") || " +
                     "is_field_overflow(" + field_offset + ", "+ field_size + ", buffer_size) ||\n" +
                     "        m_this.m_" + field_name +" == 0 ||\n" +
                     "        is_handle_overflow(m_this.m_" + field_name +", OBJECT_OFFSET, buffer_size) ||\n" +
                     "        is_string_overflow(m_this.m_" + field_name +", buffer_size)) {\n" +
                     "        return " + defalult_c + ";\n" +
                     "    }\n" +
                     "    uint8_t *str_addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name +
                     " + OBJECT_OFFSET);\n" +
                     "    return (char *)str_addr;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_bytes_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();
    string field_handle = "m_this.m_" + field_name;

    m_head_string += generate_deprecated_attribute(field_desc) + "void " + field_name +
                     "(uint8_t *&" + field_name + "_content, uint32_t &" + field_name + "_length) const;\n";
    m_impl_string += "void " + m_object_name + "::" + field_name + "(uint8_t *&" + field_name + "_content, uint32_t &" +
                     field_name + "_length) const\n" +
                     "{\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", "+ field_size + ") || "+
                     "is_field_overflow(" + field_offset + ", "+ field_size + ", buffer_size) ||\n" +
                     "        " + field_handle +" == 0 ||\n" +
                     "        is_handle_overflow(" + field_handle +", OBJECT_OFFSET, buffer_size) ||\n" +
                     "        is_string_overflow(" + field_handle +", buffer_size)) {\n" +
                     "        " + field_name + "_content = nullptr;\n" +
                     "        " + field_name + "_length = 0;\n"
                     "        return;\n"
                     "    }\n" +
                     "    uint8_t *content_addr = this->calc_addr<uint8_t *>(this->m_this.m_" +
                     field_name + ");\n"
                     "    uint32_t bytes_size = *(uint32_t *)(content_addr);\n" +
                     "    " + field_name + "_content = content_addr + OBJECT_OFFSET;\n" +
                     "    " + field_name + "_length = bytes_size;\n"
                     "}\n";
}

void CppMsgProcessor::generate_enum_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string variable_type = CppCommon::get_variable_type(field_desc);
    string prefix = CppCommon::get_enum_prefix(field_desc->get_definedname());
    string defalult = field_desc->has_default() ? (variable_type + "::" + prefix +
                      field_desc->get_default_value()) : (variable_type + "_MIN");

    m_head_string += generate_deprecated_attribute(field_desc) + variable_type + " " + field_name + "() const;\n";
    m_impl_string += variable_type + " " + m_object_name +"::" + field_name + "() const\n" +
                     "{\n" +
                     generate_field_checker(field_desc, defalult) +
                     "    return this->m_this.m_" + field_name + ";\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_array_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();
    string array_size = to_string(field_desc->get_array_size());

    m_head_string += generate_deprecated_attribute(field_desc) + generate_cpptype_string(field_desc->get_type()) +
                     " " + field_name + "(uint32_t idx) const;\n";
    m_impl_string += generate_cpptype_string(field_desc->get_type()) +
        " " + m_object_name + "::" + field_name + "(uint32_t idx) const\n" +
        "{\n" +
        "    if (is_field_incompatible(" + field_offset + ", " +
        field_size + ") || is_field_overflow(" + field_offset + ", "+ field_size +
        ", flowbuffer_size()) || idx >= " + array_size + ") {\n" +
        "        return 0;\n" +
        "    }\n" +
        "    return this->m_this.m_" + field_name + "[idx];\n" +
        "}\n" +
        "\n";
}

void CppMsgProcessor::generate_nested_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();
    string field_handle = "this->m_this.m_" + field_name;
    string variable_type = CppCommon::get_variable_type(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) + variable_type + " *" + field_name + "() const;\n";
    m_impl_string += variable_type + " *" + m_object_name + "::" + field_name + "() const\n" +
                     "{\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", "+ field_size + ") || " +
                     "is_field_overflow(" + field_offset + ", "+ field_size + ", buffer_size) ||\n" +
                     "        " + field_handle + " == 0 ||\n" +
                     "        is_handle_overflow(" + field_handle + ", FLOWBUF_LAYOUT_HEADER_SIZE, buffer_size) ||\n" +
                     "        is_message_invalid(" + field_handle + ", buffer_size)) {\n" +
                     "        return nullptr;\n" +
                     "    }\n" +
                     "    return calc_addr<" + variable_type +" *>(" + field_handle + ");\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_oneof_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    generate_nested_get_code(field_desc);
}

void CppMsgProcessor::generate_scalar_vector_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string type = generate_cpptype_string(field_desc->get_type());
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();

    m_head_string += generate_deprecated_attribute(field_desc) + type + " " + field_name + "(uint32_t index) const;\n";
    m_impl_string += type + " " + m_object_name +
                     "::" + field_name + "(uint32_t index) const\n" +
                     "{\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
                     "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
                     "        m_this.m_" + field_name + " == 0 ||\n" +
                     "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
                     "        return 0;\n" +
                     "    }\n" +
                     "    uint32_t size = *this->calc_addr<uint32_t *>(this->m_this.m_" + field_name + ");\n" +
                     "    if (index >= size || is_element_overflow(this->m_this.m_" +
                     field_name + ", sizeof(" + type + "), buffer_size, index)) {\n" +
                     "        return 0;\n" +
                     "    }\n" +
                     "\n" +
                     "    uint8_t *addr = this->calc_addr<uint8_t *>(this->m_this.m_" +
                     field_name + " + OBJECT_OFFSET);\n";

    if (field_desc->get_type() == IDL_TYPE_BOOL) {
        m_impl_string += "    return *(uint8_t *)(addr + index * sizeof(" + type + "));\n}\n\n";
    } else {
        m_impl_string += "    return *(" + type + " *)(addr + index * sizeof(" + type + "));\n}\n\n";
    }

    m_head_string += generate_deprecated_attribute(field_desc) +
                     "std::vector<" + type + "> " + field_name +"() const;\n";
    m_impl_string += "std::vector<" + type + "> " + m_object_name +
                     "::" + field_name +"() const\n" +
                     "{\n" +
                     "    std::vector<" + type + "> rst;\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
                     "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
                     "        m_this.m_" + field_name + " == 0 ||\n" +
                     "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
                     "        return rst;\n" +
                     "    }\n" +
                     "    uint8_t *addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name + ");\n" +
                     "    uint32_t size = *(uint32_t *)addr;\n" +
                     "    if (is_element_overflow(this->m_this.m_" + field_name + ", sizeof(" + type +
                     "), buffer_size, size - 1)) {\n" +
                     "        return rst;\n" +
                     "    }\n" +
                     "    for (uint32_t i = 0; i < size; ++i) {\n";

    if (field_desc->get_type() == IDL_TYPE_BOOL) {
        m_impl_string += "        uint8_t " + field_name +
                         " = *(uint8_t *)(addr + OBJECT_OFFSET + i * sizeof(uint8_t));\n";
    } else {
        m_impl_string += "        " + type + " " + field_name +
                         " = *(" + type + " *)(addr + OBJECT_OFFSET + i * sizeof(" + type + "));\n";
    }
    m_impl_string += "        rst.push_back(" + field_name + ");\n" +
                     "    }\n" +
                     "    return rst;\n" +
                     "}\n\n";
}

string CppMsgProcessor::vector_get_check_return(const string &field_name, const string &default_val) const
{
    return "    if (this->m_this.m_" + field_name + " + OBJECT_OFFSET + index * sizeof(handle) > buffer_size) {\n" +
           "        return " + default_val + ";\n" +
           "    }\n";
}

void CppMsgProcessor::generate_string_vector_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();

    m_head_string += generate_deprecated_attribute(field_desc) + "std::string " +
                     field_name + "(uint32_t index) const;\n";

    m_impl_string += "std::string " + m_object_name + "::" + field_name + "(uint32_t index) const\n" +
                     "{\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
                     "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
                     "        m_this.m_" + field_name + " == 0 ||\n" +
                     "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
                     "        return std::string(\"\");\n" +
                     "    }\n" +
                     "    uint8_t *vec_addr = this->calc_addr<uint8_t *>(this->m_this.m_" +
                     field_name + " + OBJECT_OFFSET);\n" +
                     "    uint32_t size = *(uint32_t*)(vec_addr - OBJECT_OFFSET);\n" +
                     "    if (index >= size || is_element_overflow(this->m_this.m_" +
                      field_name + ", sizeof(handle), buffer_size, index)) {\n" +
                     "        return std::string(\"\");\n" +
                     "    }\n" +
                     "    handle str_offset = *(handle *)(vec_addr + index * sizeof(handle));\n" +
                     "    if (str_offset == 0 || " +
                     "is_handle_overflow(str_offset, OBJECT_OFFSET, buffer_size) || " +
                     "is_string_overflow(str_offset, buffer_size)) {\n" +
                     "        return std::string(\"\");\n" +
                     "    }\n" +
                     "    uint8_t *addr = this->calc_addr<uint8_t *>(str_offset);\n" +
                     "    uint32_t str_size = *(uint32_t *)addr;\n" +
                     "    if (str_size == 0) {\n" +
                     "        return std::string(\"\");\n" +
                     "    }\n" +
                     "    return std::string((char *)(addr + OBJECT_OFFSET), str_size - 1);\n" +
                     "}\n\n";

    m_head_string += generate_deprecated_attribute(field_desc) +
                     "std::vector<std::string> " + field_name +"() const;\n";
    m_impl_string += "std::vector<std::string> " + m_object_name + "::" + field_name +"() const\n" +
                     "{\n" +
                     "    std::vector<std::string> rst;\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
                     "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
                     "        m_this.m_" + field_name + " == 0 ||\n" +
                     "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
                     "        return rst;\n" +
                     "    }\n" +
                     "    uint32_t size = *this->calc_addr<uint32_t *>(this->m_this.m_" + field_name + ");\n" +
                     "    if (is_element_overflow(this->m_this.m_" + field_name +
                     ", sizeof(handle), buffer_size, size - 1)) {\n" +
                     "        return rst;\n" +
                     "    }\n" +
                     "    uint8_t *vec_addr = this->calc_addr<uint8_t *>(this->m_this.m_" +
                     field_name + " + OBJECT_OFFSET);\n" +
                     "    for (uint32_t index = 0; index < size; ++index) {\n" +
                     "        handle str_offset = *(handle *)(vec_addr + index * sizeof(handle));\n" +
                     "        if (str_offset == 0 || " +
                     "is_handle_overflow(str_offset, OBJECT_OFFSET, buffer_size) || " +
                     "is_string_overflow(str_offset, buffer_size)) {\n" +
                     "            rst.push_back(std::string(\"\"));\n" +
                     "            continue;\n" +
                     "        }\n" +
                     "        uint8_t *addr = this->calc_addr<uint8_t *>(str_offset);\n" +
                     "        uint32_t str_size = *(uint32_t *)addr;\n" +
                     "        std::string " + field_name + " = str_size == 0 ? std::string(\"\") : " +
                     "std::string(this->calc_addr<char *>(str_offset + OBJECT_OFFSET), str_size - 1);\n" +
                     "        rst.push_back(" + field_name + ");\n" +
                     "    }\n" +
                     "    return rst;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_bytes_vector_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();

    m_head_string += generate_deprecated_attribute(field_desc) + "const std::pair<uint8_t *, uint32_t> " +
                     field_name + "(uint32_t index) const;\n";
    m_impl_string += "const std::pair<uint8_t *, uint32_t> " +
                     m_object_name + "::" + field_name + "(uint32_t index) const\n" +
                     "{\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    std::pair<uint8_t *, uint32_t> rst = std::make_pair(nullptr, 0);\n" +
                     "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
                     "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
                     "        m_this.m_" + field_name + " == 0 ||\n" +
                     "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
                     "        return rst;\n" +
                     "    }\n" +
                     "    uint8_t *vec_addr = this->calc_addr<uint8_t *>(this->m_this.m_" +
                     field_name + " + OBJECT_OFFSET);\n" +
                     "    uint32_t size = *(uint32_t *)(vec_addr - OBJECT_OFFSET);\n" +
                     "    if (index >= size || is_element_overflow(this->m_this.m_" +
                     field_name + ", sizeof(handle), buffer_size, index)) {\n" +
                     "        return rst;\n" +
                     "    }\n" +
                     "    handle bytes_offset = *(handle *)(vec_addr + index * sizeof(handle));\n" +
                     "    if (bytes_offset == 0 || " +
                     "is_handle_overflow(bytes_offset, OBJECT_OFFSET, buffer_size) ||\n" +
                     "        is_string_overflow(bytes_offset, buffer_size)) {\n" +
                     "        return rst;\n" +
                     "    }\n" +
                     "    uint8_t *content_addr = this->calc_addr<uint8_t *>(bytes_offset);\n" +
                     "    uint32_t bytes_size = *(uint32_t *)content_addr;\n" +
                     "    rst.first = content_addr + OBJECT_OFFSET;\n" +
                     "    rst.second = bytes_size;\n" +
                     "    return rst;\n" +
                     "}\n\n";

    m_head_string += generate_deprecated_attribute(field_desc) + "const std::vector<std::pair<uint8_t *, uint32_t>> " +
                     field_name + "() const;\n";
    m_impl_string += "const std::vector<std::pair<uint8_t *, uint32_t>> " + m_object_name + "::" +
                     field_name + "() const\n" +
                     "{\n" +
                     "    std::vector<std::pair<uint8_t *, uint32_t>> vec;\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
                     "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
                     "        m_this.m_" + field_name + " == 0 ||\n" +
                     "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
                     "        return vec;\n" +
                     "    }\n" +
                     "    uint8_t *vec_addr = this->calc_addr<uint8_t *>(this->m_this.m_" +
                     field_name + ");\n" +
                     "    uint32_t size = *(uint32_t *)vec_addr;\n" +
                     "    if (size == 0 || is_element_overflow(this->m_this.m_" + field_name +
                     ", sizeof(handle), buffer_size, size - 1)) {\n" +
                     "        return vec;\n" +
                     "    }\n" +
                     "    for (uint32_t index = 0; index < size; ++index) {\n" +
                     "        handle bytes_offset = " +
                     "*(handle *)(vec_addr + OBJECT_OFFSET + index * sizeof(handle));\n" +
                     "        if (bytes_offset == 0 || " +
                     "is_handle_overflow(bytes_offset, OBJECT_OFFSET, buffer_size) ||\n" +
                     "            is_string_overflow(bytes_offset, buffer_size)) {\n" +
                     "            vec.push_back(std::make_pair(nullptr, 0));\n" +
                     "            continue;\n" +
                     "        }\n" +
                     "        uint8_t *content_addr = this->calc_addr<uint8_t *>(bytes_offset);\n" +
                     "        uint32_t bytes_size = *(uint32_t *)content_addr;\n" +
                     "        vec.push_back(std::make_pair(content_addr + OBJECT_OFFSET, bytes_size));\n" +
                     "    }\n" +
                     "    return vec;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_message_vector_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string variable_type = CppCommon::get_variable_type(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();

    m_head_string += generate_deprecated_attribute(field_desc) + variable_type + " *" +
                     field_name + "(uint32_t index) const;\n";
    m_impl_string += variable_type + " *" + m_object_name + "::" +
                     field_name + "(uint32_t index) const\n" +
                     "{\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
                     "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
                     "        m_this.m_" + field_name + " == 0 ||\n" +
                     "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
                     "        return nullptr;\n" +
                     "    }\n" +
                     "    uint32_t size = *this->calc_addr<uint32_t *>(this->m_this.m_" + field_name + ");\n" +
                     "    if (index >= size || is_element_overflow(this->m_this.m_" +
                     field_name + ", sizeof(handle), buffer_size, index)) {\n" +
                     "        return nullptr;\n" +
                     "    }\n\n" +
                     "    uint8_t *addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name + ");\n" +
                     "    handle msg_offset = *(handle *)(addr + OBJECT_OFFSET + index * sizeof(uint32_t));\n" +
                     "    if (msg_offset == 0 || " +
                     "is_handle_overflow(msg_offset, FLOWBUF_LAYOUT_HEADER_SIZE, buffer_size) || " +
                     "is_message_invalid(msg_offset, buffer_size)) {\n" +
                     "        return nullptr;\n" +
                     "    }\n" +
                     "    return calc_addr<" + variable_type + "*>(msg_offset);\n" +
                     "}\n\n";

    m_head_string += generate_deprecated_attribute(field_desc) +
                     "std::vector<" + variable_type + " *> " + field_name +"() const;\n";
    m_impl_string += "std::vector<" + variable_type + " *>" + m_object_name +
                     "::" + field_name +"() const\n" +
                     "{\n" +
                     "    std::vector<" + variable_type + " *> rst;\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
                     "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
                     "        m_this.m_" + field_name + " == 0 ||\n" +
                     "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
                     "        return rst;\n" +
                     "    }\n" +
                     "    uint8_t *addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name + ");\n" +
                     "    uint32_t size = *(uint32_t *)(addr);\n" +
                     "    if (is_element_overflow(this->m_this.m_" + field_name +
                     ", sizeof(handle), buffer_size, size - 1)) {\n" +
                     "        return rst;\n" +
                     "    }\n" +
                     "    for (uint32_t index = 0; index < size; ++index) {\n" +
                     "        handle msg_offset = *(handle *)(addr + OBJECT_OFFSET + index * sizeof(uint32_t));\n" +
                     "        if (msg_offset == 0 || " +
                     "is_handle_overflow(msg_offset, FLOWBUF_LAYOUT_HEADER_SIZE, buffer_size) || " +
                     "is_message_invalid(msg_offset, buffer_size)) {\n" +
                     "            rst.push_back(nullptr);\n" +
                     "            continue;\n"
                     "        }\n" +
                     "        rst.push_back(calc_addr<" + variable_type + "*>(msg_offset));\n" +
                     "    }\n" +
                     "    return rst;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_oneof_vector_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    generate_message_vector_get_code(field_desc);
}

void CppMsgProcessor::generate_rawdata_vector_set_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);

    m_head_string += generate_deprecated_attribute(field_desc) + "bool set_" + field_name +
        "(Flowbuffer *fb, const std::vector<Raw> &vec);\n";
    m_impl_string += "bool " + CppCommon::get_real_full_name(m_object_desc->get_fullname()) + "::set_" + field_name +
        "(Flowbuffer *fb, const std::vector<Raw> &vec)\n" +
        "{\n" +
        generate_field_checker(field_desc, "false") +
        "    if (vec.empty()) {\n" +
        "        return true;\n" +
        "    }\n" +
        "    uint32_t v_size = vec.size();\n" +
        "    uint32_t size = v_size;\n" +
        "    uint8_t *addr = nullptr;"
        "    if (v_size > (UINT32_MAX - OBJECT_OFFSET) / sizeof(RawData)) {\n" +
        "        return false;\n" +
        "    }\n" +
        "    if (this->m_this.m_" + field_name + " == 0) {\n" +
        "        addr = (uint8_t *)fb->fb_alloc(v_size * sizeof(RawData) + OBJECT_OFFSET);\n" +
        "        if (addr == nullptr) {\n" +
        "            return false;\n" +
        "        }\n" +
        "        this->m_this.m_" + field_name + " = fb->calc_offset(addr);\n" +
        "    } else {\n" +
        "        addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name + ");\n" +
        "        size = *(uint32_t *)addr;\n" +
        "        size = size > v_size ? v_size : size;\n" +
        "    }\n" +
        "    RawData *_rawdata = (RawData *)(addr + OBJECT_OFFSET);\n" +
        "    for (uint32_t i = 0; i < size; ++i) {\n" +
        "        const Raw *_raw = &vec[i];\n" +
        "        _rawdata->flag = 0;\n" +
        "        if (_raw->is_fd == 1) {\n" +
        "            _rawdata->fd = _raw->fd;\n" +
        "            _rawdata->size = _raw->size;\n" +
        "            _rawdata->is_fd = _raw->is_fd;\n" +
        "        } else {\n" +
        "            _rawdata->len = _raw->len;\n" +
        "            _rawdata->is_stream = _raw->is_stream;\n" +
        "            _rawdata->is_reserved = _raw->is_reserved;\n" +
        "            _rawdata->is_rendezvoused = _raw->is_rendezvoused;\n" +
        "        }\n" +
        "        _rawdata->ptr = _raw->ptr;\n" +
        "        if (_raw->ptr == 0) {\n" +
        "            _rawdata->len = 0;\n" +
        "        }\n" +
        "        _rawdata++;\n" +
        "    }\n" +
        "    *(uint32_t *)addr = size;\n" +
        "    return true;\n" +
        "}\n" +
        "\n";
}

void CppMsgProcessor::generate_rawdata_vector_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_handle = "this->m_this.m_" + field_name;
    string msg_name = CppCommon::get_real_full_name(m_object_desc->get_fullname());
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();

    m_head_string += generate_deprecated_attribute(field_desc) + "Raw " + field_name + "(uint32_t index) const;\n";
    m_impl_string += "Raw " + msg_name + "::" + field_name + "(uint32_t index) const\n" + "{\n" +
        "    Raw _raw;\n" +
        "    uint32_t buffer_size = this->flowbuffer_size();\n" +
        CppCommon::generate_memset_code(4, "&_raw", "sizeof(_raw)", "0", "sizeof(_raw)", "_raw") +
        "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
        "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
        "        m_this.m_" + field_name + " == 0 ||\n" +
        "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
        "        return _raw;\n" +
        "    }\n" +
        "    uint8_t *addr = this->calc_addr<uint8_t *>(" + field_handle + ");\n" +
        "    uint32_t size = *(uint32_t *)addr;\n" +
        "    if (index >= size || is_element_overflow(this->m_this.m_" +
        field_name + ", sizeof(Raw), buffer_size, index)) {\n" +
        "        return _raw;\n" +
        "    }\n" +
        "    RawData *_rawdata = (RawData *)(addr + OBJECT_OFFSET + index * sizeof(RawData));\n" +
        "    if (_rawdata->ptr == 0 || _rawdata->is_serialized == 0) {\n" +
        "        _raw.ptr = _rawdata->ptr;\n" +
        "    } else {\n" +
        "        _raw.ptr = this->calc_addr<uintptr_t>(_rawdata->offset);\n" +
        "    }\n" +
        "    _raw.len = _rawdata->len;\n" +
        "    _raw.is_stream = _rawdata->is_stream;\n" +
        "    _raw.is_reserved = _rawdata->is_reserved;\n" +
        "    _raw.is_rendezvoused = _rawdata->is_rendezvoused;\n" +
        "    _raw.is_fd = _rawdata->is_fd;\n\n" +
        "    return _raw;\n" +
        "}\n\n";

    m_head_string += generate_deprecated_attribute(field_desc) + "std::vector<Raw> " + field_name + "() const;\n";
    m_impl_string += "std::vector<Raw> " + msg_name + "::" + field_name + "() const\n" + "{\n" +
        "    std::vector<Raw> rst;\n" +
        "    uint32_t buffer_size = this->flowbuffer_size();\n" +
        "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
        "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
        "        m_this.m_" + field_name + " == 0 ||\n" +
        "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
        "        return rst;\n" +
        "    }\n" +
        "    uint8_t *addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name + ");\n" +
        "    uint32_t size = *(uint32_t *)addr;\n" +
        "    if (is_element_overflow(this->m_this.m_" + field_name + ", sizeof(Raw), buffer_size, size - 1)) {\n" +
        "        return rst;\n" +
        "    }\n" +
        "    RawData *_rawdata = (RawData *)(addr + OBJECT_OFFSET);\n" +
        "    Raw _raw;\n" +
        "    for (uint32_t i = 0; i < size; ++i) {\n" +
        "        if (_rawdata->ptr == 0 || _rawdata->is_serialized == 0) {\n" +
        "            _raw.ptr = _rawdata->ptr;\n" +
        "        } else {\n" +
        "            _raw.ptr = this->calc_addr<uintptr_t>(_rawdata->offset);\n" +
        "        }\n" +
        "        _raw.flag = 0;\n" +
        "        _raw.len = _rawdata->len;\n" +
        "        _raw.is_stream = _rawdata->is_stream;\n" +
        "        _raw.is_reserved = _rawdata->is_reserved;\n" +
        "        _raw.is_rendezvoused = _rawdata->is_rendezvoused;\n" +
        "        _raw.is_fd = _rawdata->is_fd;\n" +
        "        rst.push_back(_raw);\n" +
        "        _rawdata++;\n" +
        "    }\n" +
        "    return rst;\n" +
        "}\n\n";

    generator_size_code(field_desc);
}

void CppMsgProcessor::generate_rawdata_get_code(const std::shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();

    m_head_string += generate_deprecated_attribute(field_desc) + "Raw " + field_name + "();\n";
    m_impl_string += "Raw " + CppCommon::get_real_full_name(m_object_desc->get_fullname()) + "::" +
        field_name + "()\n" +
        "{\n" +
        "    Raw _raw;\n" +
        "    uint32_t buffer_size = this->flowbuffer_size();\n" +
        "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
        "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size)) {\n" +
        "        return _raw;\n" +
        "    }\n" +
        "    RawData *_rawdata = &m_this.m_" + field_name + ";\n" +
        "    if (_rawdata->ptr == 0 || _rawdata->is_serialized == 0) {\n" +
        "        _raw.ptr = _rawdata->ptr;\n" +
        "    } else {\n" +
        "        _raw.ptr = this->calc_addr<uintptr_t>(_rawdata->offset);\n" +
        "    }\n" +
        "    _raw.len = _rawdata->len;\n" +
        "    _raw.flag = 0;\n" +
        "    _raw.is_stream = _rawdata->is_stream;\n" +
        "    _raw.is_reserved = _rawdata->is_reserved;\n" +
        "    _raw.is_rendezvoused = _rawdata->is_rendezvoused;\n" +
        "    _raw.is_fd = _rawdata->is_fd;\n" +
        "    return _raw;\n" +
        "}\n" +
        "\n";
}

string CppMsgProcessor::generate_common_scalar_map_get_code(const std::shared_ptr<const FieldDesc>& field_desc,
    const string &field_name, const string &store_kname, const string &store_vname, const string &key_name) const
{
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();
    return string() + "    uint32_t buffer_size = this->flowbuffer_size();\n" +
           "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
           "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
           "        m_this.m_" + field_name + " == 0 ||\n" +
           "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
           "        return get_map;\n" +
           "    }\n" +
           "    uint32_t element_size = sizeof(" + store_kname + ") + sizeof(" + store_vname + ");\n" +
           "    uint8_t *addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name + ");\n" +
           "    uint32_t size = *(uint32_t*)addr;\n" +
           "    if (is_element_overflow(this->m_this.m_" +
           field_name + ", element_size, buffer_size, size - 1)) {\n" +
           "        return get_map;\n" +
           "    }\n" +
           "    for (uint32_t i = 0; i < size; ++i) {\n" +
           "        uint32_t key_offset = OBJECT_OFFSET + i * element_size;\n"
           "        uint32_t value_offset = key_offset + sizeof(" + store_kname + ");\n" +
           "        " + key_name + " key = *(" + key_name + " *)(addr + key_offset);\n";
}

void CppMsgProcessor::generate_scalar_map_scalar_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    string key_name = generate_cpptype_string(map_desc->get_key_type());
    string value_name = generate_cpptype_string(map_desc->get_value_type());
    string store_kname = (key_name == "bool") ? "uint8_t" : key_name;
    string store_vname = (value_name == "bool") ? "uint8_t" : value_name;

    m_head_string += generate_deprecated_attribute(field_desc) + value_name + " " + field_name +
                     "(" + key_name +" key) const;\n";
    m_impl_string += value_name + " " + m_object_name + "::" + field_name + "(" + key_name + " key) const\n" +
                     "{\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
                     "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
                     "        m_this.m_" + field_name + " == 0 ||\n" +
                     "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
                     "        return 0;\n" +
                     "    }\n" +
                     "    uint32_t element_size = sizeof(" + store_kname + ") + sizeof(" + store_vname + ");\n" +
                     "    uint8_t *addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name + ");\n" +
                     "    uint32_t size = *(uint32_t*)addr;\n" +
                     "    if (is_element_overflow(this->m_this.m_" +
                     field_name + ", element_size, buffer_size, size - 1)) {\n" +
                     "        return 0;\n" +
                     "    }\n" +
                     "    for (uint32_t i = 0; i < size; ++i) {\n" +
                     "        uint32_t key_offset = OBJECT_OFFSET + i * element_size;\n" +
                     "        uint32_t value_offset = key_offset + sizeof(" + store_kname + ");\n" +
                     "        if (*(" + store_kname + " *)(addr + key_offset) == key) {\n" +
                     "            return *(" + value_name + " *)(addr + value_offset);\n" +
                     "        }\n" +
                     "    }\n" +
                     "    return 0;\n" +
                     "}\n\n";

    m_head_string += generate_deprecated_attribute(field_desc) + "std::map<" + key_name + ", " + value_name +
                     "> " + field_name +"() const;\n";
    m_impl_string += "std::map<" + key_name + ", " + value_name + "> " + m_object_name + "::" + field_name +
                     "() const\n"
                     "{\n" +
                     "    std::map<" + key_name + ", " + value_name + "> get_map;\n" +
                     generate_common_scalar_map_get_code(field_desc, field_name, store_kname, store_vname, key_name) +
                     "        " + value_name + " value = *(" + value_name + " *)(addr + value_offset);\n" +
                     "        get_map.insert(std::make_pair(key, value));\n" +
                     "    }\n" +
                     "    return get_map;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_scalar_map_string_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    string key_name = generate_cpptype_string(map_desc->get_key_type());
    string store_kname = (key_name == "bool") ? "uint8_t" : key_name;
    string store_vname = "handle";

    m_head_string += generate_deprecated_attribute(field_desc) + "std::string " + field_name +
                     "(" + key_name +" key) const;\n";
    m_impl_string += "std::string " + m_object_name + "::" + field_name + "(" + key_name + " key) const\n" +
                     "{\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
                     "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
                     "        m_this.m_" + field_name + " == 0 ||\n" +
                     "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
                     "        return std::string(\"\");\n" +
                     "    }\n" +
                     "    uint32_t element_size = sizeof(" + store_kname + ") + sizeof(" + store_vname + ");\n" +
                     "    uint8_t *addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name + ");\n" +
                     "    uint32_t size = *(uint32_t*)addr;\n" +
                     "    if (is_element_overflow(this->m_this.m_" +
                     field_name + ", element_size, buffer_size, size - 1)) {\n" +
                     "        return std::string(\"\");\n" +
                     "    }\n" +
                     "    for (uint32_t i = 0; i < size; ++i) {\n" +
                     "        uint32_t key_offset = OBJECT_OFFSET + i * element_size;\n" +
                     "        uint32_t value_offset = key_offset + sizeof(" + store_kname + ");\n" +
                     "        if (*(" + store_kname + " *)(addr + key_offset) == key) {\n" +
                     "            handle str_offset = *(handle *)(addr + value_offset);\n" +
                     "            if (str_offset == 0 || " +
                     "is_handle_overflow(str_offset, OBJECT_OFFSET, buffer_size) || " +
                     "is_string_overflow(str_offset, buffer_size)) {\n" +
                     "                return std::string(\"\");\n" +
                     "            }\n" +
                     "            uint8_t *str_addr = this->calc_addr<uint8_t *>(str_offset);\n" +
                     "            uint32_t str_size = *(uint32_t *)str_addr;\n" +
                     "            if (str_size == 0) {\n" +
                     "                return std::string(\"\");\n" +
                     "            }\n" +
                     "            return std::string((const char*)str_addr + OBJECT_OFFSET, str_size - 1);\n" +
                     "        }\n" +
                     "    }\n" +
                     "    return std::string(\"\");\n" +
                     "}\n\n";

    m_head_string += generate_deprecated_attribute(field_desc) + "std::map<" + key_name + ", std::string> " +
                     field_name +"() const;\n";
    m_impl_string += "std::map<" + key_name + ", std::string> " + m_object_name + "::" + field_name + "() const\n"
                     "{\n" +
                     "    std::map<" + key_name + ", std::string> get_map;\n" +
                     generate_common_scalar_map_get_code(field_desc, field_name, store_kname, store_vname, key_name) +
                     "        handle str_offset = *(handle *)(addr + value_offset);\n" +
                     "        if (str_offset == 0 || " +
                     "is_handle_overflow(str_offset, OBJECT_OFFSET, buffer_size) || " +
                     "is_string_overflow(str_offset, buffer_size)) {\n" +
                     "            get_map.insert(std::make_pair(key, std::string(\"\")));\n" +
                     "            continue;\n" +
                     "        }\n" +
                     "        uint8_t *str_addr = this->calc_addr<uint8_t *>(str_offset);\n" +
                     "        uint32_t str_size = *(uint32_t *)str_addr;\n" +
                     "        std::string value = \"\";\n"
                     "        if (str_size != 0) {\n" +
                     "            value = std::string((const char*)str_addr + OBJECT_OFFSET, str_size - 1);\n" +
                     "        }\n" +
                     "        get_map.insert(std::make_pair(key, value));\n" +
                     "    }\n" +
                     "    return get_map;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_scalar_map_bytes_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    string key_name = generate_cpptype_string(map_desc->get_key_type());
    string store_kname = (key_name == "bool") ? "uint8_t" : key_name;
    string store_vname = "handle";

    m_head_string += generate_deprecated_attribute(field_desc) + "std::pair<uint8_t *, uint32_t> " +
                     field_name + "(" + key_name + " key) const;\n";
    m_impl_string += "std::pair<uint8_t *, uint32_t> " + m_object_name + "::" + field_name +
                     "(" + key_name + " key) const\n" +
                     "{\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
                     "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
                     "        m_this.m_" + field_name + " == 0 ||\n" +
                     "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
                     "        return std::make_pair(nullptr, 0);\n" +
                     "    }\n" +
                     "    uint32_t element_size = sizeof(" + store_kname + ") + sizeof(" + store_vname + ");\n" +
                     "    uint8_t *addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name + ");\n" +
                     "    uint32_t size = *(uint32_t*)addr;\n" +
                     "    if (is_element_overflow(this->m_this.m_" +
                     field_name + ", element_size, buffer_size, size - 1)) {\n" +
                     "        return std::make_pair(nullptr, 0);\n" +
                     "    }\n" +
                     "    for (uint32_t i = 0; i < this->" + field_name + "_size(); ++i) {\n" +
                     "        uint32_t key_offset = OBJECT_OFFSET + i * element_size;\n" +
                     "        uint32_t value_offset = key_offset + sizeof(" + store_kname + ");\n" +
                     "        if (*(" + store_kname + " *)(addr + key_offset) == key) {\n" +
                     "            handle content_offset = *(handle *)(addr + value_offset);\n" +
                     "            if (content_offset == 0 || " +
                     "is_handle_overflow(content_offset, OBJECT_OFFSET, buffer_size) || " +
                     "is_string_overflow(content_offset, buffer_size)) {\n" +
                     "                return std::make_pair(nullptr, 0);\n" +
                     "            }\n" +
                     "            uint8_t *content_addr = this->calc_addr<uint8_t *>(content_offset);\n" +
                     "            uint32_t length = *(uint32_t *)content_addr;\n" +
                     "            uint8_t *content = content_addr + OBJECT_OFFSET;\n"
                     "            return std::make_pair(content, length);\n" +
                     "        }\n" +
                     "    }\n" +
                     "    return std::make_pair(nullptr, 0);\n" +
                     "}\n\n";

    m_head_string += generate_deprecated_attribute(field_desc) + "std::map<" + key_name +
                     ", std::pair<uint8_t *, uint32_t>> " + field_name +"() const;\n";
    m_impl_string += "std::map<" + key_name + ", std::pair<uint8_t *, uint32_t>> " + m_object_name + "::" + field_name +
                     "() const\n" +
                     "{\n" +
                     "    std::map<" + key_name + ", std::pair<uint8_t *, uint32_t>> get_map;\n" +
                     generate_common_scalar_map_get_code(field_desc, field_name, store_kname, store_vname, key_name) +
                     "        handle content_offset = *(handle *)(addr + value_offset);\n" +
                     "        if (content_offset == 0 || " +
                     "is_handle_overflow(content_offset, OBJECT_OFFSET, buffer_size) || " +
                     "is_string_overflow(content_offset, buffer_size)) {\n" +
                     "            get_map.insert(std::make_pair(key, std::make_pair(nullptr, 0)));\n" +
                     "            continue;\n" +
                     "        }\n" +
                     "        uint8_t *content_addr = this->calc_addr<uint8_t *>(content_offset);\n" +
                     "        uint32_t length = *(uint32_t *)content_addr;\n" +
                     "        uint8_t *content = content_addr + OBJECT_OFFSET;\n"
                     "        get_map.insert(std::make_pair(key, std::make_pair(content, length)));\n" +
                     "    }\n" +
                     "    return get_map;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_scalar_map_enum_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    string key_name = generate_cpptype_string(map_desc->get_key_type());
    string value_name = CppCommon::get_variable_type(map_desc);
    string store_kname = (key_name == "bool") ? "uint8_t" : key_name;
    string store_vname = "int32_t";

    m_head_string += generate_deprecated_attribute(field_desc) + value_name + " " +
                     field_name + "(" + key_name +" key) const;\n";
    m_impl_string += value_name + " " + m_object_name + "::" + field_name + "(" + key_name + " key) const\n" +
                     "{\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
                     "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
                     "        m_this.m_" + field_name + " == 0 ||\n" +
                     "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
                     "        return " + value_name + "_MIN;\n" +
                     "    }\n" +
                     "    uint32_t element_size = sizeof(" + store_kname + ") + sizeof(" + store_vname + ");\n" +
                     "    uint8_t *addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name + ");\n" +
                     "    uint32_t size = *(uint32_t*)addr;\n" +
                     "    if (is_element_overflow(this->m_this.m_" +
                     field_name + ", element_size, buffer_size, size - 1)) {\n" +
                     "        return " + value_name + "_MIN;\n" +
                     "    }\n" +
                     "    for (uint32_t i = 0; i < size; ++i) {\n" +
                     "        uint32_t key_offset = OBJECT_OFFSET + i * element_size;\n" +
                     "        uint32_t value_offset = key_offset + sizeof(" + store_kname + ");\n" +
                     "        if (*(" + store_kname + " *)(addr + key_offset) == key) {\n" +
                     "            return *(" + value_name + " *)(addr + value_offset);\n" +
                     "        }\n" +
                     "    }\n" +
                     "    return " + value_name + "_MIN;\n" +
                     "}\n\n";

    m_head_string += generate_deprecated_attribute(field_desc) + "std::map<" + key_name +
                     ", " + value_name + "> " + field_name +"() const;\n";
    m_impl_string += "std::map<" + key_name + ", " + value_name + "> " + m_object_name + "::" + field_name +
                     "() const\n" +
                     "{\n" +
                     "    std::map<" + key_name + ", " + value_name + "> get_map;\n" +
                     generate_common_scalar_map_get_code(field_desc, field_name, store_kname, store_vname, key_name) +
                     "        " + value_name + " value = *(" + value_name + " *)(addr + value_offset);\n" +
                     "        get_map.insert(std::make_pair(key, value));\n" +
                     "    }\n" +
                     "    return get_map;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_scalar_map_nested_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    string key_name = generate_cpptype_string(map_desc->get_key_type());
    string value_name = CppCommon::get_variable_type(map_desc);
    string store_kname = (key_name == "bool") ? "uint8_t" : key_name;
    string store_vname = "handle";

    m_head_string += generate_deprecated_attribute(field_desc) + value_name + " *" +
                     field_name + "(" + key_name +" key) const;\n";
    m_impl_string += value_name + " *" + m_object_name + "::" + field_name + "(" + key_name + " key) const\n" +
                     "{\n" +
                     "    uint32_t buffer_size = this->flowbuffer_size();\n" +
                     "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
                     "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
                     "        m_this.m_" + field_name + " == 0 ||\n" +
                     "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
                     "        return nullptr;\n" +
                     "    }\n" +
                     "    uint32_t element_size = sizeof(" + store_kname + ") + sizeof(" + store_vname + ");\n" +
                     "    uint8_t *addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name + ");\n" +
                     "    uint32_t size = *(uint32_t*)addr;\n" +
                     "    if (is_element_overflow(this->m_this.m_" +
                     field_name + ", element_size, buffer_size, size - 1)) {\n" +
                     "        return nullptr;\n" +
                     "    }\n" +
                     "    for (uint32_t i = 0; i < size; ++i) {\n" +
                     "        uint32_t key_offset = OBJECT_OFFSET + i * element_size;\n" +
                     "        uint32_t value_offset = key_offset + sizeof(" + store_kname + ");\n" +
                     "        if (*(" + store_kname + " *)(addr + key_offset) == key) {\n" +
                     "            handle value_obj_offset = *(handle *)(addr + value_offset);\n" +
                     "            if (value_obj_offset == 0 || " +
                     "is_handle_overflow(value_obj_offset, OBJECT_OFFSET, buffer_size) || " +
                     "is_message_invalid(value_obj_offset, buffer_size)) {\n" +
                     "                return nullptr;\n" +
                     "            }\n" +
                     "            return calc_addr<" + value_name + " *>(value_obj_offset);\n" +
                     "        }\n" +
                     "    }\n" +
                     "    return nullptr;\n}\n\n";

    m_head_string += generate_deprecated_attribute(field_desc) + "std::map<" + key_name +
                     ", " + value_name + " *> " + field_name +"() const;\n";
    m_impl_string += "std::map<" + key_name + ", " + value_name + " *> " + m_object_name + "::" + field_name +
                     "() const\n" +
                     "{\n" +
                     "    std::map<" + key_name + ", " + value_name + " *> get_map;\n" +
                     generate_common_scalar_map_get_code(field_desc, field_name, store_kname, store_vname, key_name) +
                     "        handle value_obj_offset = *(handle *)(addr + value_offset);\n" +
                     "        if (value_obj_offset == 0 || " +
                     "is_handle_overflow(value_obj_offset, OBJECT_OFFSET, buffer_size) || " +
                     "is_message_invalid(value_obj_offset, buffer_size)) {\n" +
                     "            get_map.insert(std::make_pair(key, nullptr));\n" +
                     "            continue;\n" +
                     "        }\n" +
                     "        get_map.insert(std::make_pair(key, calc_addr<" + value_name +
                     " *>(value_obj_offset)));\n" +
                     "    }\n" +
                     "    return get_map;\n" +
                     "}\n\n";
}

string CppMsgProcessor::generate_string_map_get_key_gen_code(const shared_ptr<const FieldDesc>& field_desc,
    const string &field_name, const string &default_val, const string &store_kname, const string &store_vname) const
{
    string field_offset = field_desc->get_field_offset();
    string field_size = field_desc->get_field_size();
    string code = string() + "    uint32_t buffer_size = this->flowbuffer_size();\n" +
        "    if (is_field_incompatible(" + field_offset + ", " + field_size + ") || " +
        "is_field_overflow(" + field_offset + ", " + field_size + ", buffer_size) ||\n" +
        "        m_this.m_" + field_name + " == 0 ||\n" +
        "        is_handle_overflow(this->m_this.m_" + field_name + ", OBJECT_OFFSET, buffer_size)) {\n" +
        "        return " + default_val + ";\n" +
        "    }\n" +
        "    uint32_t element_size = sizeof(" + store_kname + ") + sizeof(" + store_vname + ");\n" +
        "    uint8_t *addr = this->calc_addr<uint8_t *>(this->m_this.m_" + field_name + ");\n" +
        "    uint32_t size = *(uint32_t*)addr;\n" +
        "    if (is_element_overflow(this->m_this.m_" +
        field_name + ", element_size, buffer_size, size - 1)) {\n" +
        "        return " + default_val + ";\n" +
        "    }\n" +
        "    for (uint32_t i = 0; i < size; ++i) {\n" +
        "        uint32_t key_offset = OBJECT_OFFSET + i * element_size;\n" +
        "        uint32_t value_offset = key_offset + sizeof(" + store_kname + ");\n" +
        "        handle key_str_offset = *(handle *)(addr + key_offset);\n" +
        "        std::string key_str;\n" +
        "        if (key_str_offset != 0) {\n" +
        "            if (is_handle_overflow(key_str_offset, OBJECT_OFFSET, buffer_size) || " +
        "is_string_overflow(key_str_offset, buffer_size)) {\n" +
        "                return " + default_val + ";\n" +
        "            }\n" +
        "            char* key_str_addr = this->calc_addr<char *>(key_str_offset);\n" +
        "            uint32_t key_str_size = *(uint32_t*)key_str_addr;\n" +
        "            key_str = std::string(key_str_addr + OBJECT_OFFSET, key_str_size -1);\n"+
        "        }\n";
    return code;
}

void CppMsgProcessor::generate_string_map_scalar_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    string value_name = generate_cpptype_string(map_desc->get_value_type());
    string store_kname = "handle";
    string store_vname = (value_name == "bool") ? "uint8_t" : value_name;

    m_head_string += generate_deprecated_attribute(field_desc) + value_name + " " + field_name +
                     "(std::string key) const;\n";
    m_impl_string += value_name + " " + m_object_name + "::" + field_name + "(std::string key) const\n" +
                     "{\n" +
                     generate_string_map_get_key_gen_code(field_desc, field_name, "0", store_kname, store_vname) +
                     "        if (key_str == key) {\n" +
                     "            return *(" + value_name + " *)(addr + value_offset);\n" +
                     "        }\n" +
                     "    }\n" +
                     "    return 0;\n" +
                     "}\n\n";

    m_head_string += generate_deprecated_attribute(field_desc) + "std::map<std::string, " + value_name +
                     "> " + field_name +"() const;\n";
    m_impl_string += "std::map<std::string, " + value_name + "> " + m_object_name + "::" + field_name + "() const\n"
                     "{\n" +
                     "    std::map<std::string, " + value_name + "> get_map;\n" +
                     generate_string_map_get_key_gen_code(field_desc, field_name, "get_map", store_kname, store_vname) +
                     "        " + value_name + " value = *(" + value_name + " *)(addr + value_offset);\n" +
                     "        get_map.insert(std::make_pair(key_str, value));\n" +
                     "    }\n" +
                     "    return get_map;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_string_map_string_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string store_kname = "handle";
    string store_vname = "handle";

    m_head_string += generate_deprecated_attribute(field_desc) + "std::string " + field_name +
                     "(std::string key) const;\n";
    m_impl_string += "std::string " + m_object_name + "::" + field_name + "(std::string key) const\n" +
                     "{\n" +
                     generate_string_map_get_key_gen_code(field_desc, field_name, "std::string(\"\")",
                                                          store_kname, store_vname) +
                     "        if (key_str == key) {\n" +
                     "            handle value_str_offset = *(handle *)(addr + value_offset);\n" +
                     "            if (value_str_offset == 0 || " +
                     "is_handle_overflow(value_str_offset, OBJECT_OFFSET, buffer_size) || " +
                     "is_string_overflow(value_str_offset, buffer_size)) {\n" +
                     "                return std::string(\"\");\n" +
                     "            }\n" +
                     "            uint8_t * value_str_addr = this->calc_addr<uint8_t *>(value_str_offset);\n" +
                     "            uint32_t value_str_size = *(uint32_t *)value_str_addr;\n" +
                     "            return std::string((char*)value_str_addr + OBJECT_OFFSET, value_str_size - 1);\n" +
                     "        }\n" +
                     "    }\n" +
                     "    return std::string(\"\");\n" +
                     "}\n\n";

    m_head_string += generate_deprecated_attribute(field_desc) + "std::map<std::string, std::string>" +
                     field_name + "() const;\n";
    m_impl_string += "std::map<std::string, std::string> " + m_object_name + "::" + field_name + "() const\n"
                     "{\n" +
                     "    std::map<std::string, std::string> get_map;\n" +
                     generate_string_map_get_key_gen_code(field_desc, field_name, "get_map", store_kname, store_vname) +
                     "        handle value_str_offset = *(handle *)(addr + value_offset);\n" +
                     "        if (value_str_offset == 0 || " +
                     "is_handle_overflow(value_str_offset, OBJECT_OFFSET, buffer_size) || " +
                     "is_string_overflow(value_str_offset, buffer_size)) {\n" +
                     "            get_map.insert(std::make_pair(key_str, \"\"));\n" +
                     "            continue;\n" +
                     "        }\n" +
                     "        uint8_t* value_str_addr = this->calc_addr<uint8_t *>(value_str_offset);\n" +
                     "        uint32_t value_str_size = *(uint32_t *)value_str_addr;\n" +
                     "        std::string tmp_vstr((char*)value_str_addr + OBJECT_OFFSET, value_str_size - 1);\n" +
                     "        get_map.insert(std::make_pair(key_str, tmp_vstr));\n" +
                     "    }\n" +
                     "    return get_map;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_string_map_bytes_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    string store_kname = "handle";
    string store_vname = "handle";

    m_head_string += generate_deprecated_attribute(field_desc) + "std::pair<uint8_t *, uint32_t> " +
                     field_name + "(std::string key) const;\n";
    m_impl_string += "std::pair<uint8_t *, uint32_t> " + m_object_name + "::" + field_name +
                     "(std::string key) const\n" +
                     "{\n" +
    generate_string_map_get_key_gen_code(field_desc, field_name, "std::make_pair(nullptr, 0)",
        store_kname, store_vname) +
                     "        if (key_str == key) {\n" +
                     "            handle content_offset = *(handle *)(addr + value_offset);\n" +
                     "            if (content_offset == 0 || " +
                     "is_handle_overflow(content_offset, OBJECT_OFFSET, buffer_size) || " +
                     "is_string_overflow(content_offset, buffer_size)) {\n" +
                     "                return std::make_pair(nullptr, 0);\n" +
                     "            }\n" +
                     "            uint8_t *content_addr = this->calc_addr<uint8_t *>(content_offset);\n" +
                     "            uint32_t length = *(uint32_t *)content_addr;\n" +
                     "            uint8_t *content = content_addr + OBJECT_OFFSET;\n" +
                     "            return std::make_pair(content, length);\n" +
                     "        }\n" +
                     "    }\n" +
                     "    return std::make_pair(nullptr, 0);\n" +
                     "}\n\n";

    m_head_string += generate_deprecated_attribute(field_desc) + "std::map<std::string" +
                     ", std::pair<uint8_t *, uint32_t>> " + field_name +"() const;\n";
    m_impl_string += "std::map<std::string, std::pair<uint8_t *, uint32_t>> " + m_object_name + "::" + field_name +
                     "() const\n"
                     "{\n" +
                     "    std::map<std::string, std::pair<uint8_t *, uint32_t>> get_map;\n" +
                     generate_string_map_get_key_gen_code(field_desc, field_name, "get_map", store_kname, store_vname) +
                     "        handle content_offset = *(handle *)(addr + value_offset);\n" +
                     "        if (content_offset == 0 || " +
                     "is_handle_overflow(content_offset, OBJECT_OFFSET, buffer_size) || " +
                     "is_string_overflow(content_offset, buffer_size)) {\n" +
                     "            get_map.insert(std::make_pair(key_str, std::make_pair(nullptr, 0)));\n" +
                     "            continue;\n" +
                     "        }\n" +
                     "        uint8_t *content_addr = this->calc_addr<uint8_t *>(content_offset);\n" +
                     "        uint32_t length = *(uint32_t *)content_addr;\n" +
                     "        uint8_t *content = content_addr + OBJECT_OFFSET;\n" +
                     "        get_map.insert(std::make_pair(key_str, std::make_pair(content, length)));\n" +
                     "    }\n" +
                     "    return get_map;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_string_map_enum_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    string value_name = CppCommon::get_variable_type(map_desc);
    string store_kname = "handle";
    string store_vname = "int32_t";

    m_head_string += generate_deprecated_attribute(field_desc) + value_name + " " +
                     field_name + "(std::string key) const;\n";
    m_impl_string += value_name + " " + m_object_name + "::" + field_name + "(std::string key) const\n" +
                     "{\n" +
    generate_string_map_get_key_gen_code(field_desc, field_name, " " + value_name + "_MIN",
        store_kname, store_vname) +
                     "        if (key_str == key) {\n" +
                     "            return *(" + value_name + " *)(addr + value_offset);\n" +
                     "        }\n" +
                     "    }\n" +
                     "    return " + value_name + "_MIN;\n" +
                     "}\n\n";

    m_head_string += generate_deprecated_attribute(field_desc) + "std::map<std::string, " + value_name + ">"+
                     field_name + "() const;\n";
    m_impl_string += "std::map<std::string, " + value_name + "> " + m_object_name + "::" + field_name + "() const\n"
                     "{\n" +
                     "    std::map<std::string, " + value_name + " > get_map;\n" +
                     generate_string_map_get_key_gen_code(field_desc, field_name, "get_map", store_kname, store_vname) +
                     "        " + value_name + " value = *(" + value_name + " *)(addr + value_offset);\n" +
                     "        get_map.insert(std::make_pair(key_str, value));\n" +
                     "    }\n" +
                     "    return get_map;\n" +
                     "}\n\n";
}

void CppMsgProcessor::generate_string_map_nested_get_code(const shared_ptr<const FieldDesc>& field_desc)
{
    string field_name = get_lower_fieldname(field_desc);
    std::shared_ptr<MapDesc> map_desc = field_desc->get_submap_desc();
    string value_name = CppCommon::get_variable_type(map_desc);
    string store_kname = "handle";
    string store_vname = "handle";

    m_head_string += generate_deprecated_attribute(field_desc) + value_name + " *" +
                     field_name + "(std::string key) const;\n";
    m_impl_string += value_name + " *" + m_object_name + "::" + field_name + "(std::string key) const\n" +
                     "{\n" +
                     generate_string_map_get_key_gen_code(field_desc, field_name, "nullptr", store_kname, store_vname) +
                     "        if (key_str == key) {\n" +
                     "            handle value_obj_offset = *(handle *)(addr + value_offset);\n" +
                     "            if (value_obj_offset == 0 || " +
                     "is_handle_overflow(value_obj_offset, OBJECT_OFFSET, buffer_size) || " +
                     "is_message_invalid(value_obj_offset, buffer_size)) {\n" +
                     "                return nullptr;\n" +
                     "            }\n" +
                     "            return calc_addr<" + value_name + "*>(value_obj_offset);\n" +
                     "        }\n" +
                     "    }\n" +
                     "    return nullptr;\n}\n\n";

    m_head_string += generate_deprecated_attribute(field_desc) + "std::map<std::string" +
                     ", " + value_name + " *> " + field_name +"() const;\n";
    m_impl_string += "std::map<std::string, " + value_name + " *> " + m_object_name + "::" + field_name + "() const\n"
                     "{\n" +
                     "    std::map<std::string, " + value_name + " *> get_map;\n" +
                     generate_string_map_get_key_gen_code(field_desc, field_name, "get_map", store_kname, store_vname) +
                     "            handle value_obj_offset = *(handle *)(addr + value_offset);\n" +
                     "            if (value_obj_offset == 0 || " +
                     "is_handle_overflow(value_obj_offset, OBJECT_OFFSET, buffer_size) || " +
                     "is_message_invalid(value_obj_offset, buffer_size)) {\n" +
                     "                get_map.insert(std::make_pair(key_str, nullptr));\n" +
                     "                continue;\n" +
                     "            }\n" +
                     "        get_map.insert(std::make_pair(key_str, calc_addr<" + value_name +
                     " *>(value_obj_offset)));\n" +
                     "    }\n" +
                     "    return get_map;\n" +
                     "}\n\n";
}

}
}
