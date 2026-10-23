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

#include <string>
#include <iostream>
#include <fstream>
#include <unistd.h>
#include <sys/stat.h>
#include "flowbuf_generator.h"

namespace flowbuf {
using namespace std;

bool FlowbufGenerator::open_file(std::fstream &code_fs, const std::string &file_path)
{
    struct stat st;
    int ret = access(file_path.data(), W_OK);
    if (ret == 0) {
#ifdef _WIN32
        if (stat(file_path.data(), &st) == 0 && !S_ISREG(st.st_mode)) {
#else
        if (lstat(file_path.data(), &st) == 0 && !S_ISREG(st.st_mode)) {
#endif
            std::cout << "Invalid file: " + file_path + ".\n" << std::endl;
            return false;
        }
    } else {
        if (errno != ENOENT) {
            return false;
        }
    }

    code_fs.open(file_path, std::fstream::out | std::fstream::trunc);
    if (!code_fs.is_open()) {
        m_err = true;
        std::cout << "Failed to open file, file path: " + file_path + ".\n" << std::endl;
        return false;
    }
    return true;
}

void FlowbufGenerator::close_file(std::fstream &code_fs) const
{
    code_fs.close();
}

bool FlowbufGenerator::generate_allfiles(const std::vector<std::shared_ptr<FileDesc>> files_desc,
    const std::vector<std::string> &output_path)
{
    bool succeed = true;
    for (uint32_t i = 0; i < files_desc.size(); i++) {
        if (!generate_onefile(*files_desc[i], output_path[i])) {
            succeed = false;
        }
    }
    return succeed;
}
}