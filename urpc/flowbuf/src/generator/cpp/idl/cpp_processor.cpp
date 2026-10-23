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

#include "cpp_processor.h"
#include <algorithm>
#include <iostream>
#include <sstream>
#include "cpp_generator.h"
#include "flowbuffer.h"

namespace flowbuf {
namespace cpp {

using namespace std;

const BaseType CPP_TYPE_TABLE[] = {
    {"", 0},
    {"bool", sizeof(bool)},
    {"int8_t", sizeof(int8_t)},
    {"uint8_t", sizeof(uint8_t)},
    {"int16_t", sizeof(int16_t)},
    {"uint16_t", sizeof(uint16_t)},
    {"int32_t", sizeof(int32_t)},
    {"uint32_t", sizeof(uint32_t)},
    {"int64_t", sizeof(int64_t)},
    {"uint64_t", sizeof(uint64_t)},
    {"float", sizeof(float)},
    {"double", sizeof(double)},
    {"string", sizeof(handle)},
    {"enum", sizeof(int32_t)},
    {"message", sizeof(handle)},
    {"array", 0},
    {"map", sizeof(handle)},
    {"vector", sizeof(handle)},
    {"union", sizeof(handle)},
    {"point", 0},
    {"bytes", sizeof(handle)},
    {"raw", sizeof(RawData)},
};

string generate_cpptype_string(IdlType type)
{
    return CPP_TYPE_TABLE[static_cast<uint32_t>(type)].m_type_name;
}

uint32_t generate_cpptype_size(IdlType type)
{
    return CPP_TYPE_TABLE[static_cast<uint32_t>(type)].m_type_size;
}

std::string get_lower_fieldname(const shared_ptr<const FieldDesc>& field_desc)
{
    auto lower_str = field_desc->get_name();
    (void)transform(lower_str.begin(), lower_str.end(), lower_str.begin(), ::tolower);
    return lower_str;
}

template <class T>
bool CppProcessor<T>::generate_code()
{
    generate_field_offset();
    generate_static_function();
    generate_serialize_function();
    generate_deserialize_function();
    generate_raw_release_function();
    generate_field_function();
    generate_self_definition();
    return !this->m_err;
}

template bool CppProcessor<OneofDesc>::generate_code();
template bool CppProcessor<MessageDesc>::generate_code();

template <class T>
void CppProcessor<T>::generate_serialize_function_without_raw()
{
    generate_parameterless_serialize_common_part();
    m_head_string += "\n        flowbuf_convert_sgl(sgl_d, sgl);\n";
    m_head_string += "\n        return sgl;\n";
    m_head_string += "    }\n\n";

    generate_parametric_serialize_common_part();
    m_head_string += "        return 0;\n";
    m_head_string += "    }\n\n";

    generate_parametric_serialize_common_part_dynamic();
    m_head_string += "        return 0;\n";
    m_head_string += "    }\n\n";
}

template void CppProcessor<OneofDesc>::generate_serialize_function_without_raw();
template void CppProcessor<MessageDesc>::generate_serialize_function_without_raw();

template <class T>
void CppProcessor<T>::generate_serialize_function_with_raw()
{
    generate_parameterless_serialize_common_part();
    m_head_string += "\n        if (!this->serialize_raw(&sgl_d, sgl_d.sge_num, offset)) {\n";
    m_head_string += "            sgl.sge_num = 0;\n";
    m_head_string += "            return sgl;\n";
    m_head_string += "        }\n";
    m_head_string += "        flowbuf_convert_sgl(sgl_d, sgl);\n";
    m_head_string += "        return sgl;\n";
    m_head_string += "    }\n\n";

    generate_parametric_serialize_common_part();
    m_head_string += "        if (!this->serialize_raw(&sgl_d, sgl_d.sge_num, offset)) {\n";
    m_head_string += CppCommon::generate_memset_code(12, "&sgl_d", "sizeof(sgl_d)", "0", "sizeof(sgl_d)", "-1");
    m_head_string += "            return -1;\n";
    m_head_string += "        }\n\n";

    m_head_string += "        flowbuf_convert_sgl(sgl_d, *sgl);\n";
    m_head_string += "        return 0;\n";
    m_head_string += "    }\n\n";

    generate_parametric_serialize_common_part_dynamic();
    m_head_string += "        if (!this->serialize_raw(sgl_d, sgl_d->sge_num, offset)) {\n";
    m_head_string += CppCommon::generate_memset_code(12, "sgl_d", "sizeof(*sgl_d)", "0", "sizeof(*sgl_d)", "-1");
    m_head_string += "            return -1;\n";
    m_head_string += "        }\n\n";

    m_head_string += "        return 0;\n";
    m_head_string += "    }\n\n";

    generate_rawdata_serialize();
    generate_rawdata_deserialize();
}

template void CppProcessor<OneofDesc>::generate_serialize_function_with_raw();
template void CppProcessor<MessageDesc>::generate_serialize_function_with_raw();

template<class T>
void CppProcessor<T>::generate_helper_code()
{
    m_head_string += "\n    uint32_t get_this_size() const\n";
    m_head_string += "    {\n";
    m_head_string += "        return this->m_this._size;\n";
    m_head_string += "    }\n\n";

    m_head_string += "    handle get_self() const\n";
    m_head_string += "    {\n";
    m_head_string += "        return this->m_this._self;\n";
    m_head_string += "    }\n\n";

    m_head_string += "    uint8_t *get_base_addr() const\n";
    m_head_string += "    {\n";
    m_head_string += "        return (uint8_t *)&this->m_this - this->m_this._self;\n";
    m_head_string += "    }\n\n";

    m_head_string += "    void release(uint32_t head_offset = 0)\n";
    m_head_string += "    {\n";
    m_head_string += "        Allocator allocator = get_flowbuf_allocator();\n";
    m_head_string += "        void* addr = (void*)((uint8_t*)&m_this - get_self());\n";
    if (this->m_object_desc->has_raw()) {
        m_head_string += "        uint64_t size = *(uint32_t*)addr;\n";
        m_head_string += "        uint64_t freed_addr = (uintptr_t)addr + size;\n";
        m_head_string += "        check_and_release_raw(freed_addr);\n";
    }
    m_head_string += "        allocator.free((void *)((uintptr_t)addr - head_offset));\n";
    m_head_string += "    }\n\n";
    m_head_string += "private:\n";
}

template void CppProcessor<OneofDesc>::generate_helper_code();
template void CppProcessor<MessageDesc>::generate_helper_code();

template<class T>
void CppProcessor<T>::generate_check_field_function()
{
    m_head_string += "    " + this->m_object_name + "() {};\n" +
                     "    ~" + this->m_object_name + "() {};\n\n";

    m_head_string += "    uint32_t flowbuffer_size() const\n";
    m_head_string += "    {\n";
    m_head_string += "        return *(uint32_t *)((uint8_t *)&this->m_this - this->m_this._self);\n";
    m_head_string += "    }\n\n";

    m_head_string += "    template<typename T> T calc_addr(handle offset) const\n";
    m_head_string += "    {\n";
    m_head_string += "        return reinterpret_cast<T>((uint8_t *)&this->m_this - this->m_this._self + offset);\n";
    m_head_string += "    }\n";

    m_head_string += R"(
    inline bool is_field_incompatible(uint32_t field_msg_offset, const uint32_t field_size) const
    {
        return field_msg_offset + field_size > m_this._size;
    }

    inline bool is_field_overflow(uint32_t field_msg_offset, const uint32_t field_size,
                                  const uint32_t buffer_size) const
    {
        return m_this._self >= buffer_size || field_msg_offset + field_size > buffer_size - m_this._self;
    }

    inline bool is_handle_overflow(const handle data_handle, const uint32_t data_size,
                                   const uint32_t buffer_size) const
    {
        return data_handle >= buffer_size || data_size > buffer_size - data_handle;
    }

    inline bool is_message_invalid(const handle msg_handle, const uint32_t buffer_size) const
    {
        uint8_t *obj_addr = calc_addr<uint8_t *>(msg_handle);
        uint32_t msg_size = *(uint32_t*)obj_addr;

        return msg_size >= buffer_size || msg_handle > buffer_size - msg_size ||
            *(uint32_t*)(obj_addr + OBJECT_OFFSET) != msg_handle;
    }

    inline bool is_string_overflow(const handle str_handle, const uint32_t buffer_size) const
    {
        uint8_t *data_addr = calc_addr<uint8_t *>(str_handle);
        uint32_t str_length = *(uint32_t *)(data_addr);

        return str_length == 0 || str_length >= buffer_size || str_handle + OBJECT_OFFSET > buffer_size - str_length;
    }

    inline bool is_element_overflow(const handle vec_handle, const uint32_t ele_size,
        const uint32_t buffer_size, const uint32_t index) const
    {
        uint64_t total_vec_size = ((uint64_t)index + 1) * ele_size;

        return total_vec_size >= buffer_size || vec_handle + OBJECT_OFFSET > buffer_size - total_vec_size;
    }
)";
}

template void CppProcessor<OneofDesc>::generate_check_field_function();
template void CppProcessor<MessageDesc>::generate_check_field_function();


template<class T>
void CppProcessor<T>::generate_single_nested_raw_release(const std::string& field_name)
{
    m_impl_string += "    auto* _" + field_name + " = " + field_name + "();\n" +
        "    if (_" + field_name + " != nullptr) {\n" +
        "        _" + field_name + "->check_and_release_raw(freed_addr);\n" +
        "    }\n";
}

template void CppProcessor<OneofDesc>::generate_single_nested_raw_release(const std::string& field_name);
template void CppProcessor<MessageDesc>::generate_single_nested_raw_release(const std::string& field_name);

template<class T>
void CppProcessor<T>::generate_repeated_nested_raw_release(const std::string& field_name)
{
    m_impl_string += "    auto _" + field_name + " = " + field_name + "();\n" +
        "    uint32_t " + field_name + "_size = _" + field_name + ".size();\n" +
        "    for (uint32_t i = 0; i < " + field_name + "_size; ++i) {\n" +
        "        auto obj = _" + field_name + "[i];\n" +
        "        if (obj != nullptr) {\n" +
        "            obj->check_and_release_raw(freed_addr);\n" +
        "        }\n" +
        "    }\n";
}

template void CppProcessor<MessageDesc>::generate_repeated_nested_raw_release(const std::string& field_name);

template<class T>
void CppProcessor<T>::generate_serialize_function()
{
    if (this->m_object_desc->has_raw()) {
        generate_serialize_function_with_raw();
    } else {
        generate_serialize_function_without_raw();
    }
}

template void CppProcessor<OneofDesc>::generate_serialize_function();
template void CppProcessor<MessageDesc>::generate_serialize_function();


template<class T>
void CppProcessor<T>::generate_deserialize_function()
{
    m_head_string += "    static " + this->m_object_name + " *deserialize(FlowbufSgl *ptr);\n";
    m_head_string += "    static " + this->m_object_name + " *deserialize(void *ptr);\n";

    m_impl_string += this->m_object_name + "* " + this->m_object_name + "::deserialize(FlowbufSgl *ptr)\n{\n" +
        "    if (ptr == nullptr || ptr->sge_num == 0) {\n" +
        "        return nullptr;\n" +
        "    }\n" +
        "    FlowbufSge sge[FLOWBUF_SGE_NUM];\n" +
        "    FlowbufSglDynamic sgl = {sge, 0};\n" +
        "    flowbuf_convert_sgl(*ptr, sgl);\n";

    if (this->m_object_desc->has_raw()) {
            m_impl_string += "    " + this->m_object_name + "* obj = flowbuf::deserialize<" + this->m_object_name +
            ">((uint8_t*)(uintptr_t)sgl.sge[0].addr, sgl.sge[0].length);\n" +
            "    if (obj == nullptr) {\n" +
            "        return nullptr;\n" +
            "    }\n" +
            "    uint64_t used_sge_size = *(uint32_t *)sgl.sge[0].addr;\n"+
            "    uint32_t index = 0;\n" +
            "    if (!obj->deserialize_raw(sgl, index, used_sge_size)) {\n" +
            "        return nullptr;\n" +
            "    }\n" +
            "    return obj;\n" +
            "}\n\n";
    } else {
        m_impl_string += "    return flowbuf::deserialize<" + this->m_object_name +
            ">((uint8_t*)(uintptr_t)sgl.sge[0].addr, sgl.sge[0].length);\n" +
            "}\n\n";
    }

    m_impl_string += this->m_object_name + "* " + this->m_object_name + "::deserialize(void *ptr)\n" +
        "{\n" +
        "    if (ptr == nullptr) {\n" +
        "        return nullptr;\n" +
        "    }\n" +
        "    FlowbufSglDynamic *sgl = (FlowbufSglDynamic *)ptr;\n" +
        "    if (sgl->sge_num == 0) {\n" +
        "        return nullptr;\n" +
        "    }\n";

    if (this->m_object_desc->has_raw()) {
            m_impl_string += "    " + this->m_object_name + "* obj = flowbuf::deserialize<" + this->m_object_name +
            ">((uint8_t*)(uintptr_t)sgl->sge[0].addr, sgl->sge[0].length);\n" +
            "    if (obj == nullptr) {\n" +
            "        return nullptr;\n" +
            "    }\n" +
            "    uint64_t used_sge_size = *(uint32_t *)sgl->sge[0].addr;\n"+
            "    uint32_t index = 0;\n" +
            "    if (!obj->deserialize_raw(*sgl, index, used_sge_size)) {\n" +
            "        return nullptr;\n" +
            "    }\n" +
            "    return obj;\n" +
            "}\n\n";
    } else {
        m_impl_string += "    return flowbuf::deserialize<" + this->m_object_name +
            ">((uint8_t*)(uintptr_t)sgl->sge[0].addr, sgl->sge[0].length);\n" +
            "}\n\n";
    }
}

template void CppProcessor<OneofDesc>::generate_deserialize_function();
template void CppProcessor<MessageDesc>::generate_deserialize_function();

template<class T>
void CppProcessor<T>::generate_array_code(const shared_ptr<const FieldDesc>& field_desc)
{
    auto type = field_desc->get_type();
    if (is_scalar_type(type)) {
        generate_array_get_code(field_desc);
        generate_array_set_code(field_desc);
    }
}

template void CppProcessor<OneofDesc>::generate_array_code(const shared_ptr<const FieldDesc>& field_desc);
template void CppProcessor<MessageDesc>::generate_array_code(const shared_ptr<const FieldDesc>& field_desc);

template<class T>
void CppProcessor<T>::generate_single_code(const shared_ptr<const FieldDesc>& field_desc)
{
    auto type = field_desc->get_type();
    if (is_scalar_type(type)) {
        generate_scalar_get_code(field_desc);
        generate_scalar_set_code(field_desc);
    } else if (type == IDL_TYPE_STRING) {
        generate_string_get_code(field_desc);
        generate_string_set_code(field_desc);
    } else if (type == IDL_TYPE_BYTES) {
        generate_bytes_get_code(field_desc);
        generate_bytes_set_code(field_desc);
    } else if (type == IDL_TYPE_ENUM) {
        generate_enum_get_code(field_desc);
        generate_enum_set_code(field_desc);
    } else if (type == IDL_TYPE_MESSAGE) {
        generate_nested_get_code(field_desc);
        generate_nested_set_code(field_desc);
    } else if (type == IDL_TYPE_UNION) {
        generate_oneof_get_code(field_desc);
        generate_oneof_set_code(field_desc);
    } else if (type == IDL_TYPE_RAWDATA) {
        generate_rawdata_get_code(field_desc);
        generate_rawdata_set_code(field_desc);
    } else {
        cout << "unknown type: " << generate_cpptype_string(type) << endl;
        this->m_err = true;
        return;
    }
}

template void CppProcessor<OneofDesc>::generate_single_code(const shared_ptr<const FieldDesc>& field_desc);
template void CppProcessor<MessageDesc>::generate_single_code(const shared_ptr<const FieldDesc>& field_desc);

template<class T>
string CppProcessor<T>::generate_deprecated_attribute(const shared_ptr<const FieldDesc>& field_desc) const
{
    return field_desc->is_deprecated() ? "    __attribute__((deprecated)) " : "    ";
}

template
string CppProcessor<OneofDesc>::generate_deprecated_attribute(const shared_ptr<const FieldDesc>& field_desc) const;
template
string CppProcessor<MessageDesc>::generate_deprecated_attribute(const shared_ptr<const FieldDesc>& field_desc) const;

template<class T>
string CppProcessor<T>::get_head_code() const
{
    return m_head_string;
}

template string CppProcessor<OneofDesc>::get_head_code() const;
template string CppProcessor<MessageDesc>::get_head_code() const;

template<class T>
string CppProcessor<T>::get_impl_code() const
{
    return m_impl_string;
}

template string CppProcessor<OneofDesc>::get_impl_code() const;
template string CppProcessor<MessageDesc>::get_impl_code() const;

template<class T>
void CppProcessor<T>::generate_parameterless_serialize_common_part()
{
    m_head_string += "    FlowbufSgl serialize()\n";
    m_head_string += "    {\n";
    m_head_string += "        FlowbufSge sges[FLOWBUF_SGE_NUM];\n";
    m_head_string += "        FlowbufSglDynamic sgl_d = {sges, 1};\n";
    m_head_string += "        FlowbufSgl sgl;\n";
    m_head_string += "        uint8_t *base_addr = (uint8_t *)&this->m_this - m_this._self;\n";
    m_head_string += "        uint32_t offset = *(uint32_t *)base_addr;\n";
    m_head_string += "        struct FlowbufSge *sge = sgl_d.sge;\n\n";
    m_head_string += "        *(handle *)(base_addr + sizeof(uint32_t)) = m_this._self;\n";
    m_head_string += "        sge->addr = (uint64_t)base_addr;\n";
    m_head_string += "        sge->length = offset;\n";
    m_head_string += "        sge->flag = 0;\n";
}

template void CppProcessor<OneofDesc>::generate_parameterless_serialize_common_part();
template void CppProcessor<MessageDesc>::generate_parameterless_serialize_common_part();

template<class T>
void CppProcessor<T>::generate_parametric_serialize_common_part()
{
    m_head_string += "    int serialize(FlowbufSgl *sgl)\n";
    m_head_string += "    {\n";
    m_head_string += "        if (sgl == nullptr) {\n";
    m_head_string += "            return -1;\n";
    m_head_string += "        }\n";
    m_head_string += "        FlowbufSge sges[FLOWBUF_SGE_NUM];\n";
    m_head_string += "        FlowbufSglDynamic sgl_d = {sges, 1};\n";
    m_head_string += "        uint8_t *base_addr = (uint8_t *)&this->m_this - m_this._self;\n";
    m_head_string += "        uint32_t offset = *(uint32_t *)base_addr;\n";
    m_head_string += "        FlowbufSge *sge = sgl_d.sge;\n\n";
    m_head_string += "        *(handle *)(base_addr + sizeof(uint32_t)) = m_this._self;\n";
    m_head_string += "        sge->addr = (uint64_t)base_addr;\n";
    m_head_string += "        sge->length = offset;\n";
    m_head_string += "        sge->flag = 0;\n";
    m_head_string += "        flowbuf_convert_sgl(sgl_d, *sgl);\n\n";
}

template void CppProcessor<OneofDesc>::generate_parametric_serialize_common_part();
template void CppProcessor<MessageDesc>::generate_parametric_serialize_common_part();

template<class T>
void CppProcessor<T>::generate_parametric_serialize_common_part_dynamic()
{
    m_head_string += "    int serialize(void *ptr)\n";
    m_head_string += "    {\n";
    m_head_string += "        if (ptr == nullptr) {\n";
    m_head_string += "            return -1;\n";
    m_head_string += "        }\n";
    m_head_string += "        FlowbufSglDynamic *sgl_d = (FlowbufSglDynamic *)ptr;\n";
    m_head_string += "        uint8_t *base_addr = (uint8_t *)&this->m_this - m_this._self;\n";
    m_head_string += "        uint32_t offset = *(uint32_t *)base_addr;\n";
    m_head_string += "        FlowbufSge *sge = sgl_d->sge;\n\n";
    m_head_string += "        *(handle *)(base_addr + sizeof(uint32_t)) = m_this._self;\n";
    m_head_string += "        sge->addr = (uint64_t)base_addr;\n";
    m_head_string += "        sge->length = offset;\n";
    m_head_string += "        sge->flag = 0;\n";
    m_head_string += "        sgl_d->sge_num = 1;\n\n";
}

template void CppProcessor<OneofDesc>::generate_parametric_serialize_common_part_dynamic();
template void CppProcessor<MessageDesc>::generate_parametric_serialize_common_part_dynamic();

}
}
