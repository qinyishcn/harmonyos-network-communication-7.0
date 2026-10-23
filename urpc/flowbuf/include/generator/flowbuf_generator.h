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

#ifndef CODE_FLOWBUF_GENERATOR_H
#define CODE_FLOWBUF_GENERATOR_H

#include <vector>
#include <memory>
#include "../idl_parser/flowbuf_descriptor.h"

namespace flowbuf {
class  FlowbufGenerator {
public:
    FlowbufGenerator() : m_err(false) {}
    virtual ~FlowbufGenerator() {};

    bool open_file(std::fstream &code_fs, const std::string &file_path);
    void close_file(std::fstream &code_fs) const;

    virtual bool generate_onefile(const FileDesc &fd, const std::string &output_path) = 0;
    virtual bool generate_allfiles(const std::vector<std::shared_ptr<FileDesc>> files_desc,
        const std::vector<std::string> &output_path);
protected:
    bool m_err;
};

}

#endif