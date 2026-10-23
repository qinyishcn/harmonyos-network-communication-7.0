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

#ifndef CPP_ONEOF_PROCESSOR_H
#define CPP_ONEOF_PROCESSOR_H

#include <memory>
#include "cpp_generator.h"
#include "cpp_processor.h"
#include "cpp_common.h"

namespace flowbuf {
namespace cpp {
using namespace std;

class CppOneofProcessor : public CppProcessor<OneofDesc> {
public:
    explicit CppOneofProcessor(const shared_ptr<FileDesc> file_desc, const shared_ptr<OneofDesc> oneof_desc)
        : CppProcessor(file_desc, oneof_desc) {}

private:
    // code frame
    void generate_field_offset() final;
    void generate_static_function() final;
    void generate_raw_release_function() final;
    void generate_field_function() final;
    void generate_self_definition() final;
    void generate_rawdata_serialize() final;
    void generate_rawdata_deserialize() final;

    // function implement

    void generate_single_raw_release_function(const std::shared_ptr<const FieldDesc>& field_desc);

    void generate_scalar_set_code(const std::shared_ptr<const FieldDesc>& field_desc) final;
    void generate_string_set_code(const std::shared_ptr<const FieldDesc>& field_desc) final;
    void generate_bytes_set_code(const std::shared_ptr<const FieldDesc>& field_desc) final;
    void generate_enum_set_code(const std::shared_ptr<const FieldDesc>& field_desc) final;
    void generate_array_set_code(const std::shared_ptr<const FieldDesc>& field_desc) final;
    void generate_nested_set_code(const std::shared_ptr<const FieldDesc>& field_desc) final;
    void generate_oneof_set_code(const std::shared_ptr<const FieldDesc>& field_desc) final;
    void generate_rawdata_set_code(const std::shared_ptr<const FieldDesc>& field_desc) final;

    void generate_scalar_get_code(const std::shared_ptr<const FieldDesc>& field_desc) final;
    void generate_string_get_code(const std::shared_ptr<const FieldDesc>& field_desc) final;
    void generate_bytes_get_code(const std::shared_ptr<const FieldDesc>& field_desc) final;
    void generate_enum_get_code(const std::shared_ptr<const FieldDesc>& field_desc) final;
    void generate_array_get_code(const std::shared_ptr<const FieldDesc>& field_desc) final;
    void generate_nested_get_code(const std::shared_ptr<const FieldDesc>& field_desc) final;
    void generate_oneof_get_code(const std::shared_ptr<const FieldDesc>& field_desc) final;
    void generate_rawdata_get_code(const std::shared_ptr<const FieldDesc>& field_desc) final;

    void generate_oneof_field_enum_definition();
    void generate_oneof_field_control_func();
    string generate_oneof_setting_template(const string& field_name) const;
    string generate_oneof_getting_template(const std::shared_ptr<const FieldDesc>& field_desc,
        const string& field_name, const string& ret_str) const;
};

}
}

#endif /* CPP_ONEOF_PROCESSOR_H */
