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

#ifndef CPP_COMMON_H
#define CPP_COMMON_H

#include <memory>
#include <string>
#include "flowbuf_descriptor.h"

namespace flowbuf {

class CppCommon {
public:
    struct PkgNamespace {
        std::string namespace_begin;
        std::string namespace_end;
    };

    static std::string get_fd_includes(const FileDesc &fd);

    // get current package namespace info. package a.b will be generated as namespace a { namespace b { ... } }
    static PkgNamespace get_namespace_info(const std::string &package_str);

    // get service request and response type. return type includes namespace info
    static std::string get_service_request_type(const std::shared_ptr<const MethodDesc>& method_desc);
    static std::string get_service_reply_type(const std::shared_ptr<const MethodDesc>& method_desc);

    // get message field variable type. return type includes namespace info
    static std::string get_variable_type(const std::shared_ptr<const FieldDesc>& field_desc);

    // get map field variable type. return type includes namespace info
    static std::string get_variable_type(const std::shared_ptr<const MapDesc>& map_desc);

    // here we generate inner type like out.inner as outer_inner
    static std::string get_real_full_name(const std::string& fullname);

    // get typename. if type is inner type, replace . with _
    static std::string get_typename(const std::string& defiend_name);

    // get namespce form package, replace . in package with ::
    static std::string get_namespace(const std::string& defiend_package);

    static std::string get_enum_prefix(const std::string& fullname);

    static std::string generate_memcpy_code(int n, const std::string dst, const std::string dst_max,
        const std::string src, const std::string count, const std::string ret);

    static std::string generate_memset_code(int n, const std::string dst, const std::string dst_max,
        const std::string c, const std::string count, const std::string ret);

    static std::string generate_copyright();

private:
    static std::string get_real_typename(bool is_import, const std::string& package, const std::string& name);
};

}

#endif
