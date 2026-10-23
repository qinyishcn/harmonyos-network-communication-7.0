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

#ifndef CPP_PROCESSOR_H
#define CPP_PROCESSOR_H

#include <string>
#include <fstream>
#include <memory>

#include "flowbuf_generator.h"
#include "flowbuf_processor.h"

namespace flowbuf {
namespace cpp {
using namespace std;

struct BaseType {
    string m_type_name;
    uint32_t m_type_size;
};

constexpr int PARAM_TAIL_LENGTH = 2;

string generate_cpptype_string(IdlType type);
uint32_t generate_cpptype_size(IdlType type);
std::string get_lower_fieldname(const shared_ptr<const FieldDesc>& field_desc);

template <class T>
class CppProcessor : public FlowBufProcessor<T> {
public:
    explicit CppProcessor(const shared_ptr<FileDesc> file_desc, const std::shared_ptr<T> object_desc)
        : FlowBufProcessor<T>(file_desc, object_desc),
        m_default_field_num(0) {}
    ~CppProcessor() override {};
    bool generate_code() override;

    void generate_array_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_single_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_serialize_function_without_raw();
    void generate_serialize_function_with_raw();
    void generate_helper_code();
    void generate_check_field_function();
    void generate_single_nested_raw_release(const std::string& field_name);
    void generate_repeated_nested_raw_release(const std::string& field_name);
    string get_head_code() const;
    string get_impl_code() const;

protected:
    string generate_deprecated_attribute(const std::shared_ptr<const FieldDesc>& field_desc) const;

    uint32_t m_default_field_num;
    string m_head_string;
    string m_impl_string;

private:
    // code frame
    void generate_serialize_function();
    void generate_deserialize_function();
    virtual void generate_field_offset() = 0;
    virtual void generate_static_function() = 0;
    virtual void generate_raw_release_function() = 0;
    virtual void generate_field_function() = 0;
    virtual void generate_self_definition() = 0;
    virtual void generate_rawdata_serialize() = 0;
    virtual void generate_rawdata_deserialize() = 0;

    // function implement
    virtual void generate_scalar_set_code(const std::shared_ptr<const FieldDesc>& field_desc) = 0;
    virtual void generate_string_set_code(const std::shared_ptr<const FieldDesc>& field_desc) = 0;
    virtual void generate_bytes_set_code(const std::shared_ptr<const FieldDesc>& field_desc) = 0;
    virtual void generate_enum_set_code(const std::shared_ptr<const FieldDesc>& field_desc) = 0;
    virtual void generate_array_set_code(const std::shared_ptr<const FieldDesc>& field_desc) = 0;
    virtual void generate_nested_set_code(const std::shared_ptr<const FieldDesc>& field_desc) = 0;
    virtual void generate_oneof_set_code(const std::shared_ptr<const FieldDesc>& field_desc) = 0;
    virtual void generate_rawdata_set_code(const std::shared_ptr<const FieldDesc>& field_desc) = 0;

    virtual void generate_scalar_get_code(const std::shared_ptr<const FieldDesc>& field_desc) = 0;
    virtual void generate_string_get_code(const std::shared_ptr<const FieldDesc>& field_desc) = 0;
    virtual void generate_bytes_get_code(const std::shared_ptr<const FieldDesc>& field_desc) = 0;
    virtual void generate_enum_get_code(const std::shared_ptr<const FieldDesc>& field_desc) = 0;
    virtual void generate_array_get_code(const std::shared_ptr<const FieldDesc>& field_desc) = 0;
    virtual void generate_nested_get_code(const std::shared_ptr<const FieldDesc>& field_desc) = 0;
    virtual void generate_oneof_get_code(const std::shared_ptr<const FieldDesc>& field_desc) = 0;
    virtual void generate_rawdata_get_code(const std::shared_ptr<const FieldDesc>& field_desc) = 0;

    void generate_parameterless_serialize_common_part();
    void generate_parametric_serialize_common_part();
    void generate_parametric_serialize_common_part_dynamic();
};
}
}

#endif
