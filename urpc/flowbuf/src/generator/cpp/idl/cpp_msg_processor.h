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

#ifndef CPP_MEG_PROCESSOR_H
#define CPP_MEG_PROCESSOR_H

#include <memory>
#include "cpp_common.h"
#include "cpp_processor.h"

namespace flowbuf {
namespace cpp {
using namespace std;

class CppMsgProcessor : public CppProcessor<MessageDesc> {
public:
    CppMsgProcessor(const shared_ptr<FileDesc> file, const shared_ptr<MessageDesc> msg_desc)
        : CppProcessor(file, msg_desc) {}

private:

    // code frame
    void generate_field_offset() final;
    void generate_static_function() final;
    void generate_raw_release_function() final;
    void generate_field_function() final;
    void generate_self_definition() final;

    void generate_param_construction();
    void generate_default_param_limit(const shared_ptr<const FieldDesc>& field_desc,
        string& param_default_str) const;
    void generate_default_param_construction(const shared_ptr<const FieldDesc>& field_desc,
        string& param_default_str, string& param_default_body_str) const;

    void generate_vector_construction(const shared_ptr<const FieldDesc>& field_desc,
        string& input_param, string& func_body_str) const;
    void generate_map_construction(const shared_ptr<const FieldDesc>& field_desc,
        string& input_param, string& func_body_str) const;
    void generate_array_construction(const shared_ptr<const FieldDesc>& field_desc,
        string& input_param, string& func_body_str) const;
    void generate_single_construction(const shared_ptr<const FieldDesc>& field_desc,
        string& input_param, string& func_body_str, string& param_default_str,
        string& param_default_body_str);

    void generate_rawdata_vector_serialize(bool has_repeated_rawdata);
    void generate_rawdata_serialize() final;
    void generate_single_rawdata_serialize(const std::shared_ptr<FieldDesc>& field_desc);
    void generate_single_nested_raw_serialize(const string& variable_type, const string& field_name);
    void generate_repeated_rawdata_serialize(const std::shared_ptr<FieldDesc>& field_desc, bool& has_repeated_rawdata);
    void generate_repeated_nested_raw_serialize(const string& variable_type, const string& field_name);
    void generate_rawdata_deserialize() final;
    void generate_single_rawdata_deserialize(const std::shared_ptr<FieldDesc>& field_desc);
    void generate_single_nested_raw_deserialize(const string& variable_type, const string& field_name);
    void generate_repeated_rawdata_deserialize(const std::shared_ptr<FieldDesc>& field_desc);
    void generate_repeated_nested_raw_deserialize(const string& variable_type, const string& field_name);

    // function implement
    void generate_vector_code(const shared_ptr<const FieldDesc>& field_desc);
    void generate_map_code(const std::shared_ptr<const FieldDesc>& field_desc);

    string generate_field_checker(const shared_ptr<const FieldDesc>& field_desc,
        const std::string& ret_str) const;
    void generator_size_code(const shared_ptr<const FieldDesc>& field_desc);
    string generate_map_alloc_code(const string &store_kname, const string &store_vname,
        const string &field_name) const;
    string generate_string_map_set_key_gen_code() const;
    string generate_string_map_get_key_gen_code(const shared_ptr<const FieldDesc>& field_desc,
        const string &field_name, const string &default_val, const string &store_kname,
        const string &store_vname) const;
    void common_vector_set_generated_code(const shared_ptr<const FieldDesc>& field_desc, const string &type,
    const string &set_code, const string &reset_code);
    string check_handle_size(const string &field_name) const;
    string vector_get_check_return(const string &field_name, const string &default_val) const;

    // deserialize raw related functions
    void generate_deserialize_single_raw(std::string const& raw_field_name);

    void generate_single_raw_release_function(const shared_ptr<const FieldDesc>& field_desc);
    void generate_repeated_raw_release_function(const shared_ptr<const FieldDesc>& field_desc);

    void generate_scalar_set_code(const shared_ptr<const FieldDesc>& field_desc) final;
    void generate_string_set_code(const shared_ptr<const FieldDesc>& field_desc) final;
    void generate_bytes_set_code(const shared_ptr<const FieldDesc>& field_desc) final;
    void generate_enum_set_code(const shared_ptr<const FieldDesc>& field_desc) final;
    void generate_array_set_code(const shared_ptr<const FieldDesc>& field_desc) final;
    void generate_nested_set_code(const shared_ptr<const FieldDesc>& field_desc) final;
    void generate_oneof_set_code(const shared_ptr<const FieldDesc>& field_desc) final;
    void generate_scalar_vector_set_code(const shared_ptr<const FieldDesc>& field_desc);
    void generate_string_vector_set_code(const shared_ptr<const FieldDesc>& field_desc);
    void generate_bytes_vector_set_code(const shared_ptr<const FieldDesc>& field_desc);
    void generate_message_vector_set_code(const shared_ptr<const FieldDesc>& field_desc);
    void generate_oneof_vector_set_code(const shared_ptr<const FieldDesc>& field_desc);
    void generate_rawdata_set_code(const std::shared_ptr<const FieldDesc>& field_desc) final;
    void generate_rawdata_vector_set_code(const std::shared_ptr<const FieldDesc>& field_desc);

    string generate_common_scalar_map_get_code(const std::shared_ptr<const FieldDesc>& field_desc,
        const string &field_name, const string &store_kname, const string &store_vname, const string &key_name) const;
    void generate_scalar_map_scalar_set_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_scalar_map_string_set_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_scalar_map_bytes_set_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_scalar_map_enum_set_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_scalar_map_nested_set_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_string_map_scalar_set_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_string_map_string_set_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_string_map_bytes_set_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_string_map_enum_set_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_string_map_nested_set_code(const std::shared_ptr<const FieldDesc>& field_desc);

    void generate_scalar_get_code(const shared_ptr<const FieldDesc>& field_desc) final;
    void generate_string_get_code(const shared_ptr<const FieldDesc>& field_desc) final;
    void generate_bytes_get_code(const shared_ptr<const FieldDesc>& field_desc) final;
    void generate_enum_get_code(const shared_ptr<const FieldDesc>& field_desc) final;
    void generate_array_get_code(const shared_ptr<const FieldDesc>& field_desc) final;
    void generate_nested_get_code(const shared_ptr<const FieldDesc>& field_desc) final;
    void generate_oneof_get_code(const shared_ptr<const FieldDesc>& field_desc) final;
    void generate_scalar_vector_get_code(const shared_ptr<const FieldDesc>& field_desc);
    void generate_string_vector_get_code(const shared_ptr<const FieldDesc>& field_desc);
    void generate_bytes_vector_get_code(const shared_ptr<const FieldDesc>& field_desc);
    void generate_message_vector_get_code(const shared_ptr<const FieldDesc>& field_desc);
    void generate_oneof_vector_get_code(const shared_ptr<const FieldDesc>& field_desc);
    void generate_rawdata_get_code(const std::shared_ptr<const FieldDesc>& field_desc) final;
    void generate_rawdata_vector_get_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_scalar_map_scalar_get_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_scalar_map_string_get_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_scalar_map_bytes_get_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_scalar_map_enum_get_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_scalar_map_nested_get_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_string_map_scalar_get_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_string_map_string_get_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_string_map_bytes_get_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_string_map_enum_get_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_string_map_nested_get_code(const std::shared_ptr<const FieldDesc>& field_desc);
};

}
}

#endif /* CPP_PROCESSOR_H */
