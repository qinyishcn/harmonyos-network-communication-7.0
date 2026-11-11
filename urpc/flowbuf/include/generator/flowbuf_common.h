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

#ifndef FLOWBUF_COMMON_H
#define FLOWBUF_COMMON_H

#include <vector>
#include <memory>
#include <string>
#include <map>
#include "flowbuf_descriptor.h"

namespace flowbuf {

#ifdef _WIN32
constexpr char SLASH = '\\';
#else
constexpr char SLASH = '/';
#endif

struct FormatTime {
    std::string year;
    std::string month;
    std::string day;
};

// get all import module in generated go files
std::string get_all_import_package(const FileDesc& fd);

// get package path. eg. path.name => path/name
std::string GetPackagePath(const std::string& package_str);

// get dir from package path. eg. path.name => {path, name}
std::vector<std::string> get_package_dir(const std::string& package_path);

// get import files pacakge name and corresponding import module name in generated go files.
// eg. path.name => name path/name
std::map<std::string, std::string> rename_import_package(const FileDesc& fd);

// get generated go files pacakge name. eg. path.name => name
std::string get_package_name(const FileDesc& fd);

std::string get_variable_type(const std::shared_ptr<const FieldDesc>& field_desc, const std::string& rename_package);
std::string get_variable_type(const std::shared_ptr<const MapDesc>& map_desc, const std::string& rename_package);

const std::string GetFirstUpper(const std::string &str);
const std::string GetAllUpper(const std::string &str);
const std::string GetAllLower(const std::string &str);

const std::string CreateAndGetDirPath(const std::string outputPath, const std::string mPackageName);
std::string GetEnumPrefix(const std::string& fullname);
std::string GetRealFullName(const std::string& fullname);

std::string ReplaceWith(const std::string& input_str, const char origin, const std::string& target);
std::string GetNamespace(const std::string& defiend_package);
std::string GetTypename(const std::string& defiend_name);
std::string GetRealTypename(bool is_import, const std::string& package, const std::string& name);
bool IsSubdir(const std::string pkg_str);
bool Mkdirs(std::string const& path);

bool check_service_legitimate(const FileDesc &fd);
FormatTime get_time();

}
#endif
