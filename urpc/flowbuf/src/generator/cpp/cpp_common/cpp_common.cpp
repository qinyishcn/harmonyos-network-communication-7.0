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

#include "cpp_common.h"
#include <sstream>
#include "flowbuf_common.h"

using namespace flowbuf;

std::string CppCommon::get_fd_includes(const FileDesc &fd)
{
    std::string includeStr;
    auto mp = fd.get_import_map();
    for (auto it = mp.cbegin(); it != mp.cend(); ++it) {
        includeStr += "#include \"" + it->second.m_filedesc->get_name() + ".fb.h\"\n";
    }

    return includeStr;
}

CppCommon::PkgNamespace CppCommon::GetNamespaceInfo(const std::string &packageStr)
{
    std::stringstream input(packageStr);
    std::string namespaceStr;
    std::string tailStr;
    std::string tmp;
    while (getline(input, tmp, '.')) {
        namespaceStr += "namespace "  + tmp + " {\n";
        tailStr +="}\n";
    }
    return {namespaceStr, tailStr};
}

std::string CppCommon::get_service_request_type(const std::shared_ptr<const MethodDesc>& method_desc)
{
    return GetRealTypename(method_desc->is_import(MethodDesc::TYPE_REQUEST),
        method_desc->get_package(MethodDesc::TYPE_REQUEST),
        method_desc->get_field_name(MethodDesc::TYPE_REQUEST));
}

std::string CppCommon::get_service_reply_type(const std::shared_ptr<const MethodDesc>& method_desc)
{
    return GetRealTypename(method_desc->is_import(MethodDesc::TYPE_REPLY),
        method_desc->get_package(MethodDesc::TYPE_REPLY),
        method_desc->get_field_name(MethodDesc::TYPE_REPLY));
}

std::string CppCommon::get_variable_type(const std::shared_ptr<const FieldDesc>& field_desc)
{
    return GetRealTypename(field_desc->is_import(), field_desc->get_defined_package(),
        field_desc->get_definedname());
}

std::string CppCommon::get_variable_type(const std::shared_ptr<const MapDesc>& map_desc)
{
    return GetRealTypename(map_desc->is_import(), map_desc->get_defined_package(),
        map_desc->get_value_typename().m_name);
}

std::string CppCommon::GetRealFullName(const std::string& fullname)
{
    return ReplaceWith(fullname, '.', "_");
}

std::string CppCommon::GetEnumPrefix(const std::string& fullname)
{
    auto pos = fullname.find_last_of('.');
    if (pos != std::string::npos) {
        auto tmp = fullname + "_";
        return ReplaceWith(tmp, '.', "_");
    }

    return "";
}

std::string CppCommon::GetTypename(const std::string& defiendName)
{
    return ReplaceWith(defiendName, '.', "_");
}

std::string CppCommon::GetNamespace(const std::string& defiendPackage)
{
    return "::" + ReplaceWith(defiendPackage, '.', "::");
}

std::string CppCommon::GetRealTypename(bool isImport, const std::string& package, const std::string& name)
{
    if (isImport) {
        auto namespaceStr = GetNamespace(package);
        auto typenameStr = GetTypename(name);
        return namespaceStr + "::" + typenameStr;
    } else {
        return GetTypename(name);
    }
}

std::string CppCommon::GenerateMemcpyCode(int n, const std::string dst, const std::string dstMax,
    const std::string src, const std::string count, const std::string ret)
{
    std::string tab(n, ' ');
    return tab + "if (" + count + " != 0 &&\n" +
        tab + "    memcpy_s(" + dst + ", " + dstMax + ", " + src + ", " + count + ") != EOK) {\n" +
        tab + "    return " + ret + ";\n" +
        tab + "}\n";
}

std::string CppCommon::GenerateMemsetCode(int n, const std::string dst, const std::string dstMax,
    const std::string c, const std::string count, const std::string ret)
{
    std::string tab(n, ' ');
    return tab + "if (memset_s(" + dst + ", " + dstMax + ", " + c + ", " + count + ") != EOK) {\n" +
        tab + "    return " + ret + ";\n" +
        tab + "}\n";
}

std::string CppCommon::GenerateCopyright()
{
    return "";
}
