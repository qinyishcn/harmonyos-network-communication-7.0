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
    std::string include_str;
    auto mp = fd.get_import_map();
    for (auto it = mp.cbegin(); it != mp.cend(); ++it) {
        include_str += "#include \"" + it->second.m_filedesc->get_name() + ".fb.h\"\n";
    }

    return include_str;
}

CppCommon::PkgNamespace CppCommon::get_namespace_info(const std::string &package_str)
{
    std::stringstream input(package_str);
    std::string namespace_str;
    std::string tail_str;
    std::string tmp;
    while (getline(input, tmp, '.')) {
        namespace_str += "namespace "  + tmp + " {\n";
        tail_str +="}\n";
    }
    return {namespace_str, tail_str};
}

std::string CppCommon::get_service_request_type(const std::shared_ptr<const MethodDesc>& method_desc)
{
    return get_real_typename(method_desc->is_import(MethodDesc::TYPE_REQUEST),
                             method_desc->get_package(MethodDesc::TYPE_REQUEST),
                             method_desc->get_field_name(MethodDesc::TYPE_REQUEST));
}

std::string CppCommon::get_service_reply_type(const std::shared_ptr<const MethodDesc>& method_desc)
{
    return get_real_typename(method_desc->is_import(MethodDesc::TYPE_REPLY),
                             method_desc->get_package(MethodDesc::TYPE_REPLY),
                             method_desc->get_field_name(MethodDesc::TYPE_REPLY));
}

std::string CppCommon::get_variable_type(const std::shared_ptr<const FieldDesc>& field_desc)
{
    return get_real_typename(field_desc->is_import(), field_desc->get_defined_package(),
                             field_desc->get_definedname());
}

std::string CppCommon::get_variable_type(const std::shared_ptr<const MapDesc>& map_desc)
{
    return get_real_typename(map_desc->is_import(), map_desc->get_defined_package(),
                             map_desc->get_value_typename().m_name);
}

std::string CppCommon::get_real_full_name(const std::string& fullname)
{
    return replace_with(fullname, '.', "_");
}

std::string CppCommon::get_enum_prefix(const std::string& fullname)
{
    auto pos = fullname.find_last_of('.');
    if (pos != std::string::npos) {
        auto tmp = fullname + "_";
        return replace_with(tmp, '.', "_");
    }

    return "";
}

std::string CppCommon::get_typename(const std::string& defiend_name)
{
    return replace_with(defiend_name, '.', "_");
}

std::string CppCommon::get_namespace(const std::string& defiend_package)
{
    return "::" + replace_with(defiend_package, '.', "::");
}

std::string CppCommon::get_real_typename(bool is_import, const std::string& package, const std::string& name)
{
    if (is_import) {
        auto namespace_str = get_namespace(package);
        auto typename_str = get_typename(name);
        return namespace_str + "::" + typename_str;
    } else {
        return get_typename(name);
    }
}

std::string CppCommon::generate_memcpy_code(int n, const std::string dst, const std::string dst_max,
    const std::string src, const std::string count, const std::string ret)
{
    std::string tab(n, ' ');
    return tab + "if (" + count + " != 0 &&\n" +
        tab + "    memcpy_s(" + dst + ", " + dst_max + ", " + src + ", " + count + ") != EOK) {\n" +
        tab + "    return " + ret + ";\n" +
        tab + "}\n";
}

std::string CppCommon::generate_memset_code(int n, const std::string dst, const std::string dst_max,
    const std::string c, const std::string count, const std::string ret)
{
    std::string tab(n, ' ');
    return tab + "if (memset_s(" + dst + ", " + dst_max + ", " + c + ", " + count + ") != EOK) {\n" +
        tab + "    return " + ret + ";\n" +
        tab + "}\n";
}

std::string CppCommon::generate_copyright()
{
    return "";
}