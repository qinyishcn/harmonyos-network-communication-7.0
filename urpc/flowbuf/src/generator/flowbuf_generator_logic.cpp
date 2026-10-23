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

#include "flowbuf_generator_logic.h"
#include <fstream>
#include <iostream>
#include "cpp_urpc_l_generator.h"

namespace flowbuf {

template<class T>
FlowbufGenerator* createGenerator()
{
    return new T;
}

FlowbufGeneratorLogic::FlowbufGeneratorLogic()
    :m_generatorCreator({
        {"cpp_urpc_l", createGenerator<flowbuf::urpc_l::CppUrpcLGenerator>},
    })
{
}

bool FlowbufGeneratorLogic::generate(const std::string &language_type, const std::string &generator_type,
                                     const std::vector<std::shared_ptr<FileDesc>> filedescs,
                                     const std::vector<std::string> &output_path)
{
    if (language_type.empty()) {
        std::cout<< " -t is required, Language type cannot be null." <<std::endl;
        return false;
    }
    // generate plugin only (urpc_l), skip idl generation
    if (generator_type.empty() || generator_type.compare("idl") == 0) {
        std::cout << "Error: generator type must be specified as urpc_l" << std::endl;
        return false;
    }
    return generateCode(language_type, generator_type, filedescs, output_path);
}

bool FlowbufGeneratorLogic::generateCode(const std::string &language_type, const std::string &generator_type,
                                         const std::vector<std::shared_ptr<FileDesc>> filedescs,
                                         const std::vector<std::string> &output_path)
{
    std::string key = language_type + "_" + generator_type;
    if (m_generatorCreator.find(key) == m_generatorCreator.end()) {
        std::cout << "Failed to find generate code, please double check the command line. -t value: "
                  + language_type + " -g value: " << generator_type << std::endl;
        return false;
    }

    FlowbufGenerator* generator = m_generatorCreator[key]();
    bool succeed = generator->generate_allfiles(filedescs, output_path);
    if (!succeed) {
        std::cout << "Please check the warn or error information." << std::endl;
    }

    delete generator;
    return succeed;
}
}