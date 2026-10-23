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
    std::string import_pkg_str;
    auto const rename_pkg_mp = rename_import_package(fd);
    for (auto it = rename_pkg_mp.cbegin(); it != rename_pkg_mp.cend(); ++it) {
        auto package_path = get_package_path(it->first);
        if (it->second == "") {
            continue;
        } else if (is_subdir(package_path)) {
            import_pkg_str += "    " + it->second + " \"" + package_path + "\"\n";
        } else {
            import_pkg_str += "    \"" + it->second + "\"\n";
        }
    }
    return import_pkg_str;
}

std::map<std::string, std::string> rename_import_package(const FileDesc& fd)
{
    auto const mp = fd.get_import_map();
    std::map<std::string, uint32_t> package_count;
    std::map<std::string, std::string> rename_pkg_mp;
    for (auto it = mp.cbegin(); it != mp.cend(); ++it) {
        auto import_file = it->second.m_filedesc;
        auto pkg_str = import_file->get_package();
        if (pkg_str == fd.get_package()) {
            rename_pkg_mp[pkg_str] = "";
        } else if (is_subdir(pkg_str)) {
            auto pkg_name = get_package_name(*import_file);
            rename_pkg_mp[pkg_str] = package_count[pkg_name]++ > 0 ?
                                       pkg_name + std::to_string(package_count[pkg_name] - 1) : pkg_name;
        } else {
            rename_pkg_mp[pkg_str] = pkg_str;
        }
    }
    return rename_pkg_mp;
}

std::string replace_with(const std::string& input_str, const char origin, const std::string& target)
{
    std::stringstream input(input_str);
    std::string output_str;
    std::string tmp;
    if (getline(input, tmp, origin)) {
        output_str += tmp;
    }

    while (getline(input, tmp, origin)) {
        output_str += target;
        output_str += tmp;
    }

    return output_str;
}

std::string get_package_path(const std::string& package_str)
{
    std::string pkg_path = package_str;
    pkg_path = replace_with(package_str, '.', std::string("/"));
    return pkg_path;
}

std::vector<std::string> get_package_dir(const std::string& package_path)
{
    std::vector<std::string> pkg_dir;
    std::string::size_type begin = 0;
    std::string::size_type end = 0;
    while (package_path.find('/', begin) != std::string::npos) {
        end = package_path.find('/', begin);
        pkg_dir.push_back(package_path.substr(begin, end - begin));
        begin = end + 1;
    }
    pkg_dir.push_back(package_path.substr(begin));
    return pkg_dir;
}

std::string get_package_name(const FileDesc& fd)
{
    std::string pkg_str = fd.get_package();
    pkg_str = pkg_str.find_last_of('.') == std::string::npos ? pkg_str : pkg_str.substr(pkg_str.find_last_of('.') + 1);
    return pkg_str;
}

std::string get_variable_type(const std::shared_ptr<const FieldDesc>& field_desc, const std::string& rename_package)
{
    return get_real_typename(field_desc->is_import(), rename_package,
                             field_desc->get_definedname());
}

std::string get_variable_type(const std::shared_ptr<const MapDesc>& map_desc, const std::string& rename_package)
{
    return get_real_typename(map_desc->is_import(), rename_package, map_desc->get_value_typename().m_name);
}

std::string get_namespace(const std::string& defiend_package)
{
    return "::" + replace_with(defiend_package, '.', std::string("::"));
}

std::string get_real_typename(bool is_import, const std::string& package, const std::string& name)
{
    if (is_import && !package.empty()) {
        auto typename_str = replace_with(name, '.', std::string("_"));
        return package + "." + typename_str;
    } else {
        return replace_with(name, '.', std::string("_"));
    }
}

bool is_subdir(const std::string pkg_str)
{
    return pkg_str.find('/') != 0;
}

const std::string get_first_upper(const std::string &str)
{
    auto first_upper_str = str;
    (void)transform(first_upper_str.begin(), first_upper_str.begin() + 1, first_upper_str.begin(), ::toupper);
    return first_upper_str;
}

const std::string get_all_upper(const std::string &str)
{
    auto upper_str = str;
    (void)transform(upper_str.begin(), upper_str.end(), upper_str.begin(), ::toupper);
    return upper_str;
}

const std::string get_all_lower(const std::string &str)
{
    auto lower_str = str;
    (void)transform(lower_str.begin(), lower_str.end(), lower_str.begin(), ::tolower);
    return lower_str;
}

std::string get_real_full_name(const std::string& fullname)
{
    return replace_with(fullname, '.', std::string("_"));
}

std::string get_enum_prefix(const std::string& fullname)
{
    auto pos = fullname.find_last_of('.');
    if (pos != std::string::npos) {
        auto tmp = fullname + "_";
        return replace_with(tmp, '.', std::string("_"));
    }

    return "";
}

const std::string create_and_get_dir_path(const std::string output_path, const std::string m_package_name)
{
    std::string package_path = get_package_path(m_package_name);
    std::string current_path = output_path;
    std::vector<std::string> package_dir = get_package_dir(package_path);
    for (const auto& dir : package_dir) {
        current_path += dir + '/';
#ifdef _WIN32
        if (mkdir(current_path.data()) == 0) {
#else
        if (mkdir(current_path.data(), S_IRWXU) == 0) {
#endif
            continue;
        } else if (access(current_path.data(), W_OK) == 0) {
            continue;
        } else {
            return std::string();
        }
    }
    return output_path + package_path + '/';
}

bool mkdirs(std::string const& path)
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
    tm tm_time;
#ifdef _WIN32
    (void)localtime_s(&tm_time, &current);
#else
    (void)localtime_r(&current, &tm_time);
#endif

    FormatTime format_time;
    char return_time[256];
    format_time.year = strftime(return_time, sizeof(return_time), "%Y", &tm_time) == 0 ? "" : std::string(return_time);
    format_time.month = strftime(return_time, sizeof(return_time), "%m", &tm_time) == 0 ? "" : std::string(return_time);
    format_time.day = strftime(return_time, sizeof(return_time), "%d", &tm_time) == 0 ? "" : std::string(return_time);
    return format_time;
}
}
