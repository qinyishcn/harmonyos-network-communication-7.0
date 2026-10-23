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

#ifndef FLOWBUF_GENERATOR_FACTORY_H
#define FLOWBUF_GENERATOR_FACTORY_H

#include <string>
#include <vector>
#include <memory>
#include <map>
#include "flowbuf_generator.h"

namespace flowbuf {

class FlowbufGeneratorLogic {
public:
    FlowbufGeneratorLogic();
    bool generate(const std::string &language_type, const std::string &generator_type,
                  const std::vector<std::shared_ptr<FileDesc>> filedescs,
                  const std::vector<std::string> &output_path);
private:
    bool generateCode(const std::string &language_type, const std::string &generator_type,
                      const std::vector<std::shared_ptr<FileDesc>> filedescs,
                      const std::vector<std::string> &output_path);

    using GeneratorCreator = FlowbufGenerator* (*)();
    std::map<std::string, GeneratorCreator> m_generatorCreator;
};
}
#endif