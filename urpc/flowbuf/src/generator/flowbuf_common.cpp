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

#include "flowbuf_common.h"
#include <sstream>
#include <algorithm>
#include <unistd.h>
#include <sys/stat.h>
#include <iostream>
#include <ctime>
#ifdef _WIN32
#include <direct.h>
#endif

namespace flowbuf {

bool check_service_legitimate(const FileDesc &fd)
{
    if (fd.service_count() == 0) {
        std::cout << "Warn:The fb file does not define service." << std::endl;
        return false;
    }
    for (uint32_t i = 0; i < fd.service_count(); i++) {
        std::shared_ptr<ServiceDesc> service = fd.lookup_service(i);
        if (service == nullptr) {
            std::cout << "Error:Generate Failed, because service is nil by the index " << i
                 << std::endl;
            return false;
        }
        if (service->method_count() == 0) {
            std::cout << "Error:Failed to find rpc method in service " << service->get_name()
                 << " of package " << fd.get_package()
                 << std::endl;
            return false;
        }
    }

    return true;
}

std::string get_all_import_package(const FileDesc& fd)
{
    std::string importPkgStr;
    auto const rename_pkg_mp = rename_import_package(fd);
    for (auto it = rename_pkg_mp.cbegin(); it != rename_pkg_mp.cend(); ++it) {
        auto packagePath = GetPackagePath(it->first);
        if (it->second == "") {
            continue;
        } else if (IsSubdir(packagePath)) {
            importPkgStr += "    " + it->second + " \"" + packagePath + "\"\n";
        } else {
            importPkgStr += "    \"" + it->second + "\"\n";
        }
    }
    return importPkgStr;
}

std::map<std::string, std::string> rename_import_package(const FileDesc& fd)
{
    auto const mp = fd.get_import_map();
    std::map<std::string, uint32_t> package_count;
    std::map<std::string, std::string> rename_pkg_mp;
    for (auto it = mp.cbegin(); it != mp.cend(); ++it) {
        auto import_file = it->second.m_filedesc;
        auto pkgStr = import_file->get_package();
        if (pkgStr == fd.get_package()) {
            rename_pkg_mp[pkgStr] = "";
        } else if (IsSubdir(pkgStr)) {
            auto pkg_name = get_package_name(*import_file);
            rename_pkg_mp[pkgStr] = package_count[pkg_name]++ > 0 ?
                                       pkg_name + std::to_string(package_count[pkg_name] - 1) : pkg_name;
        } else {
            rename_pkg_mp[pkgStr] = pkgStr;
        }
    }
    return rename_pkg_mp;
}

std::string ReplaceWith(const std::string& inputStr, const char origin, const std::string& target)
{
    std::stringstream input(inputStr);
    std::string outputStr;
    std::string tmp;
    if (getline(input, tmp, origin)) {
        outputStr += tmp;
    }

    while (getline(input, tmp, origin)) {
        outputStr += target;
        outputStr += tmp;
    }

    return outputStr;
}

std::string GetPackagePath(const std::string& packageStr)
{
    std::string pkgPath = packageStr;
    pkgPath = ReplaceWith(packageStr, '.', std::string("/"));
    return pkgPath;
}

std::vector<std::string> get_package_dir(const std::string& packagePath)
{
    std::vector<std::string> pkg_dir;
    std::string::size_type begin = 0;
    std::string::size_type end = 0;
    while (packagePath.find('/', begin) != std::string::npos) {
        end = packagePath.find('/', begin);
        pkg_dir.push_back(packagePath.substr(begin, end - begin));
        begin = end + 1;
    }
    pkg_dir.push_back(packagePath.substr(begin));
    return pkg_dir;
}

std::string get_package_name(const FileDesc& fd)
{
    std::string pkgStr = fd.get_package();
    pkgStr = pkgStr.find_last_of('.') == std::string::npos ? pkgStr : pkgStr.substr(pkgStr.find_last_of('.') + 1);
    return pkgStr;
}

std::string get_variable_type(const std::shared_ptr<const FieldDesc>& field_desc, const std::string& renamePackage)
{
    return GetRealTypename(field_desc->is_import(), renamePackage,
        field_desc->get_definedname());
}

std::string get_variable_type(const std::shared_ptr<const MapDesc>& map_desc, const std::string& renamePackage)
{
    return GetRealTypename(map_desc->is_import(), renamePackage, map_desc->get_value_typename().m_name);
}

std::string GetNamespace(const std::string& defiendPackage)
{
    return "::" + ReplaceWith(defiendPackage, '.', std::string("::"));
}

std::string GetRealTypename(bool isImport, const std::string& package, const std::string& name)
{
    if (isImport && !package.empty()) {
        auto typename_str = ReplaceWith(name, '.', std::string("_"));
        return package + "." + typename_str;
    } else {
        return ReplaceWith(name, '.', std::string("_"));
    }
}

bool IsSubdir(const std::string pkgStr)
{
    return pkgStr.find('/') != 0;
}

const std::string GetFirstUpper(const std::string &str)
{
    auto firstUpperStr = str;
    (void)transform(firstUpperStr.begin(), firstUpperStr.begin() + 1, firstUpperStr.begin(), ::toupper);
    return firstUpperStr;
}

const std::string GetAllUpper(const std::string &str)
{
    auto upperStr = str;
    (void)transform(upperStr.begin(), upperStr.end(), upperStr.begin(), ::toupper);
    return upperStr;
}

const std::string GetAllLower(const std::string &str)
{
    auto lowerStr = str;
    (void)transform(lowerStr.begin(), lowerStr.end(), lowerStr.begin(), ::tolower);
    return lowerStr;
}

std::string GetRealFullName(const std::string& fullname)
{
    return ReplaceWith(fullname, '.', std::string("_"));
}

std::string GetEnumPrefix(const std::string& fullname)
{
    auto pos = fullname.find_last_of('.');
    if (pos != std::string::npos) {
        auto tmp = fullname + "_";
        return ReplaceWith(tmp, '.', std::string("_"));
    }

    return "";
}

const std::string CreateAndGetDirPath(const std::string outputPath, const std::string mPackageName)
{
    std::string packagePath = GetPackagePath(mPackageName);
    std::string currentPath = outputPath;
    std::vector<std::string> package_dir = get_package_dir(packagePath);
    for (const auto& dir : package_dir) {
        currentPath += dir + '/';
#ifdef _WIN32
        if (mkdir(currentPath.data()) == 0) {
#else
        if (mkdir(currentPath.data(), S_IRWXU) == 0) {
#endif
            continue;
        } else if (access(currentPath.data(), W_OK) == 0) {
            continue;
        } else {
            return std::string();
        }
    }
    return outputPath + packagePath + '/';
}

bool Mkdirs(std::string const& path)
{
    std::string p = path;
    std::string disk;

#ifdef _WIN32
    auto pos = path.find_first_of(":");
    if (pos != std::string::npos) {
        p = path.substr(pos + 1);
        if (!p.empty() && p[0] == SLASH) {
            p = p.substr(1);
        }
        disk = path.substr(0, pos);
    }
#endif

    if (!path.empty() && path[path.length() - 1] != SLASH) {
        p += SLASH;
    }

    std::vector<std::string> dirs;
    auto slash_pos = p.find_first_of(SLASH);
    while (slash_pos != std::string::npos) {
        auto dir = p.substr(0, slash_pos);
        dirs.emplace_back(dir);
        p = p.substr(slash_pos + 1);
        slash_pos = p.find_first_of(SLASH);
    }

    std::string tmp = disk.empty() ? "" : disk + ":" + SLASH;
    for (auto& i : dirs) {
        tmp += i + SLASH;
        if (i == "." || i == ".." || access(tmp.c_str(), F_OK) == 0) {
            continue;
        }
#ifdef _WIN32
        if (mkdir(tmp.c_str()) != 0) {
#else
        if (mkdir(tmp.c_str(), S_IRWXU) != 0) {
#endif
            std::cout << "directory[" << tmp << "] not exist and create failed." << std::endl;
            return false;
        }
    }

    if (access(path.c_str(), W_OK) != 0) {
        std::cout << "directory[" << path << "] not writable." << std::endl;
        return false;
    }
    return true;
}

FormatTime get_time()
{
    time_t current = time(nullptr);
    tm tmTime;
#ifdef _WIN32
    (void)localtime_s(&tmTime, &current);
#else
    (void)localtime_r(&current, &tmTime);
#endif

    FormatTime format_time;
    char returnTime[256];
    format_time.year = strftime(returnTime, sizeof(returnTime), "%Y", &tmTime) == 0 ? "" : std::string(returnTime);
    format_time.month = strftime(returnTime, sizeof(returnTime), "%m", &tmTime) == 0 ? "" : std::string(returnTime);
    format_time.day = strftime(returnTime, sizeof(returnTime), "%d", &tmTime) == 0 ? "" : std::string(returnTime);
    return format_time;
}
}
