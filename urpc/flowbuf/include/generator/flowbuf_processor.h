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

#ifndef FLOWBUF_PROCESSOR_H
#define FLOWBUF_PROCESSOR_H

#include <string>
#include <algorithm>
#include "flowbuf_descriptor.h"

namespace flowbuf {

struct BaseType {
    std::string m_type_name;
    uint32_t m_type_size;
};

template<class T>
class FlowBufProcessor {
public:
    explicit FlowBufProcessor(const std::shared_ptr<FileDesc> file_desc = nullptr,
                              const std::shared_ptr<T> object_desc = nullptr)
        : m_file(file_desc),
        m_object_desc(object_desc),
        m_object_name(""),
        m_code_str(""),
        m_err(false) {
            if (object_desc != nullptr) {
                m_object_name = object_desc->get_fullname();
                for (size_t i = 0; i < m_object_name.length(); ++i) {
                    if (m_object_name[i] == '.') {
                        m_object_name[i] = '_';
                    }
                }
            }
        }
    virtual ~FlowBufProcessor() {};

    virtual bool generate_code() = 0;
    std::string get_code() const
    {
        return m_code_str;
    }

protected:
    const std::shared_ptr<FileDesc> m_file;
    const std::shared_ptr<T> m_object_desc;
    std::string m_object_name;
    std::string m_code_str;
    bool m_err;
};

}

#endif /* FLOWBUF_PROCESSOR_H */