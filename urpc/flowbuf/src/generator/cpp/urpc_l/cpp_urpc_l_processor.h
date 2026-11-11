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

#ifndef CPP_URPC_L_PROCESSOR_H
#define CPP_URPC_L_PROCESSOR_H

#include <string>
#include <iostream>
#include <fstream>
#include <memory>
#include "flowbuf_processor.h"

namespace flowbuf {
namespace urpc_l {

class CppUrpcLProcessor : public FlowBufProcessor<ServiceDesc> {
public:
    explicit CppUrpcLProcessor(const std::shared_ptr<FileDesc> fd) : FlowBufProcessor(fd) {};
    bool GenerateCode() override;

    std::string GetHeadCode() const
    {
        return m_headCodeStr;
    }

    std::string GetImplCode() const
    {
        return m_implCodeStr;
    }

private:
    /* .h file */
    void generate_h(const std::shared_ptr<ServiceDesc> sd);
    void generate_stub_h(const std::shared_ptr<ServiceDesc> sd);
    void generate_service_h(const std::shared_ptr<ServiceDesc> sd);

    /* .cpp file */
    void generate_cpp(const std::shared_ptr<ServiceDesc> sd);
    void generate_stub_cpp(const std::shared_ptr<ServiceDesc> sd);
    void generate_service_cpp(const std::shared_ptr<ServiceDesc> sd);

    void generate_stub_constructor_cpp(const std::shared_ptr<ServiceDesc> sd);
    void generate_stub_method_cpp(const std::shared_ptr<ServiceDesc> sd);
    void generate_service_constructor_cpp(const std::shared_ptr<ServiceDesc> sd);
    void generate_service_method_cpp(const std::shared_ptr<ServiceDesc> sd);

    /* global */
    void GenerateToolFuncCpp();
    void GenerateBaseClass();

    void GenerateConditionalCompilationMacros(int32_t index);
    void generate_includes(const std::shared_ptr<FileDesc> fd);
    void GenerateNamespace(int32_t index);

    std::string m_fileName;
    std::string m_package;

    std::string m_headCodeStr;
    std::string m_implCodeStr;
};

}
}
#endif