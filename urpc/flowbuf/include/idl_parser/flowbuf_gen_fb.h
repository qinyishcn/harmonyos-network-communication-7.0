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

#ifndef FLOWBUF_GEN_FB_H
#define FLOWBUF_GEN_FB_H

#include <fstream>

namespace flowbuf {
class FlowbufGenFb {
public:
    void create_fbs(const std::vector<std::shared_ptr<FileDesc>> filedescs,
                    const std::vector<std::string> &output_path);

private:
    std::string splice_fullname(const std::string &package_name,
                                const std::string &defined_name,
                                bool is_import) const;
    void generate_headinfo(const std::shared_ptr<const FileDesc> fd);
    void generate_import(const std::shared_ptr<const FileDesc> fd);
    void generate_empty_message();
    void generate_one_enum(const std::shared_ptr<EnumDesc> enumdesc, int level);
    void generate_enums(const std::shared_ptr<const FileDesc> fd);
    void generate_one_oneof(const std::shared_ptr<OneofDesc> oneof, int level);
    void generate_oneofs(const std::shared_ptr<const FileDesc> fd);
    void generate_one_field(const std::shared_ptr<FieldDesc> field, const std::string &space);
    void generate_one_message(const std::shared_ptr<MessageDesc> message, int level);
    void generate_messages(const std::shared_ptr<const FileDesc> fd);
    void generate_one_service(const std::shared_ptr<ServiceDesc> service);
    void generate_services(const std::shared_ptr<const FileDesc> fd);

    std::fstream m_fb_fs;
    bool gen_empty_msg;
};
}
#endif  // FLOWBUF_GEN_FB_H