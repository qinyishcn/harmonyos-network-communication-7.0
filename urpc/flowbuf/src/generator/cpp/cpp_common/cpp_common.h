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
        std::string namespaceBegin;
        std::string namespaceEnd;
    };

    static std::string get_fd_includes(const FileDesc &fd);

    // get current package namespace info. package a.b will be generated as namespace a { namespace b { ... } }
    static PkgNamespace GetNamespaceInfo(const std::string &packageStr);

    // get service request and response type. return type includes namespace info
    static std::string get_service_request_type(const std::shared_ptr<const MethodDesc>& method_desc);
    static std::string get_service_reply_type(const std::shared_ptr<const MethodDesc>& method_desc);

    // get message field variable type. return type includes namespace info
    static std::string get_variable_type(const std::shared_ptr<const FieldDesc>& field_desc);

    // get map field variable type. return type includes namespace info
    static std::string get_variable_type(const std::shared_ptr<const MapDesc>& map_desc);

    // here we generate inner type like out.inner as outer_inner
    static std::string GetRealFullName(const std::string& fullname);

    // get typename. if type is inner type, replace . with _
    static std::string GetTypename(const std::string& defiendName);

    // get namespce form package, replace . in package with ::
    static std::string GetNamespace(const std::string& defiendPackage);

    static std::string GetEnumPrefix(const std::string& fullname);

    static std::string GenerateMemcpyCode(int n, const std::string dst, const std::string dstMax,
        const std::string src, const std::string count, const std::string ret);

    static std::string GenerateMemsetCode(int n, const std::string dst, const std::string dstMax,
        const std::string c, const std::string count, const std::string ret);

    static std::string GenerateCopyright();

private:
    static std::string GetRealTypename(bool isImport, const std::string& package, const std::string& name);
};

}

#endif
