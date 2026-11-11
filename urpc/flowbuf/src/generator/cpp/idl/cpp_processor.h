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
    string mTypeName;
    uint32_t mTypeSize;
};

constexpr int PARAM_TAIL_LENGTH = 2;

string generate_cpptype_string(IdlType type);
uint32_t generate_cpptype_size(IdlType type);
std::string get_lower_fieldname(const shared_ptr<const FieldDesc>& field_desc);

template <class T>
class CppProcessor : public FlowBufProcessor<T> {
public:
    explicit CppProcessor(const shared_ptr<FileDesc> file_desc, const std::shared_ptr<T> objectDesc)
        : FlowBufProcessor<T>(file_desc, objectDesc),
        m_defaultFieldNum(0) {}
    ~CppProcessor() override {};
    bool GenerateCode() override;

    void generate_array_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void generate_single_code(const std::shared_ptr<const FieldDesc>& field_desc);
    void GenerateSerializeFunctionWithoutRaw();
    void GenerateSerializeFunctionWithRaw();
    void GenerateHelperCode();
    void GenerateCheckFieldFunction();
    void GenerateSingleNestedRawRelease(const std::string& fieldName);
    void GenerateRepeatedNestedRawRelease(const std::string& fieldName);
    string GetHeadCode() const;
    string GetImplCode() const;

protected:
    string generate_deprecated_attribute(const std::shared_ptr<const FieldDesc>& field_desc) const;

    uint32_t m_defaultFieldNum;
    string m_headString;
    string m_implString;

private:
    // code frame
    void GenerateSerializeFunction();
    void GenerateDeserializeFunction();
    virtual void GenerateFieldOffset() = 0;
    virtual void GenerateStaticFunction() = 0;
    virtual void GenerateRawReleaseFunction() = 0;
    virtual void GenerateFieldFunction() = 0;
    virtual void GenerateSelfDefinition() = 0;
    virtual void GenerateRawdataSerialize() = 0;
    virtual void GenerateRawdataDeserialize() = 0;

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

    void GenerateParameterlessSerializeCommonPart();
    void GenerateParametricSerializeCommonPart();
    void GenerateParametricSerializeCommonPartDynamic();
};
}
}

#endif
