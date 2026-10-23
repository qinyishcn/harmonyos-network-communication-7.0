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

#include "flowbuf_descriptor.h"

namespace flowbuf {
using namespace std;

// BaseDesc
const std::string &BaseDesc::get_name() const
{
    return m_name_details.m_name;
}

void BaseDesc::set_name(const std::string &name)
{
    m_name_details.m_name = name;
}

const Position &BaseDesc::get_name_position() const
{
    return m_name_details.m_position;
}

void BaseDesc::set_comment_front(const std::string &comment)
{
    (void)m_comment_front.append(comment);
}

const std::string &BaseDesc::get_comment_front() const
{
    return m_comment_front;
}

void BaseDesc::set_comment_end(const std::string &comment)
{
    (void)m_comment_end.append(comment);
}

const std::string &BaseDesc::get_comment_end() const
{
    return m_comment_end;
}

void BaseDesc::set_comment_sub(const std::string &comment)
{
    m_comment_sub = comment;
}

const std::string &BaseDesc::get_comment_sub() const
{
    return m_comment_sub;
}

bool BaseDesc::is_support_sensitive() const
{
    return false;
}


bool BaseDesc::is_support_deprecated() const
{
    return false;
}

bool BaseDesc::is_support_default() const
{
    return false;
}

IdlType BaseDesc::get_type() const
{
    return IDL_MAX_TYPE;
}

void BaseDesc::set_default_value(const std::string &str)
{
    // Add this to avoid codecheck
    std::string tmp = str;
    tmp.clear();
}

// FileDesc
const std::string &FileDesc::get_name(void) const
{
    return m_name;
}

const std::string &FileDesc::get_enter_name(void) const
{
    return m_enter_name;
}

void FileDesc::set_path_name(const std::string &path_name)
{
    m_path_name = path_name;
}

const std::string &FileDesc::get_path_name(void) const
{
    return m_path_name;
}

void FileDesc::set_syntax(const std::string &syntax, const std::string &comment_f, const std::string &comment_e)
{
    m_syntax.set_name(syntax);
    m_syntax.set_comment_front(comment_f);
    m_syntax.set_comment_end(comment_e);
}

const std::string &FileDesc::get_syntax(void) const
{
    return m_syntax.get_name();
}

const std::string &FileDesc::get_syntax_comment_front() const
{
    return m_syntax.get_comment_front();
}

const std::string &FileDesc::get_syntax_comment_end() const
{
    return m_syntax.get_comment_end();
}

void FileDesc::set_package(const std::string &package, const std::string &comment_f, const std::string &comment_e)
{
    m_package.set_name(package);
    m_package.set_comment_front(comment_f);
    m_package.set_comment_end(comment_e);
}

const std::string &FileDesc::get_package(void) const
{
    return m_package.get_name();
}

const std::string &FileDesc::get_package_comment_front() const
{
    return m_package.get_comment_front();
}

const std::string &FileDesc::get_package_comment_end() const
{
    return m_package.get_comment_end();
}

void FileDesc::set_comment_sub(const std::string &comment)
{
    m_comment_sub = comment;
}

const std::string &FileDesc::get_comment_sub() const
{
    return m_comment_sub;
}

void FileDesc::add_message(const std::shared_ptr<MessageDesc> message)
{
    m_vector_messages.emplace_back(message);
    std::map<std::string, std::shared_ptr<MessageDesc>>::const_iterator result =
        m_map_messages.find(message->get_fullname());
    if (result == m_map_messages.cend()) {
        m_map_messages[message->get_fullname()] = message;
    }
}

size_t FileDesc::message_count() const
{
    return m_vector_messages.size();
}

std::shared_ptr<MessageDesc> FileDesc::lookup_message(uint32_t index) const
{
    return index < message_count() ? m_vector_messages[index] : nullptr;
}

std::shared_ptr<MessageDesc> FileDesc::lookup_message(bool is_import, const std::string filename,
    const std::string name) const
{
    if (is_import) {
        auto result = lookup_import_filedesc(filename);
        if (result == nullptr) {
            return nullptr;
        }
        return result->lookup_message(false, filename, name);
    } else {
        auto re = m_map_messages.find(name);
        if (re != m_map_messages.cend()) {
            return re->second;
        }
    }
    return nullptr;
}

void FileDesc::add_service(const std::shared_ptr<ServiceDesc>service)
{
    m_vector_services.emplace_back(service);
    std::map<std::string, std::shared_ptr<ServiceDesc>>::const_iterator result =
        m_map_services.find(service->get_name());
    if (result == m_map_services.cend()) {
        m_map_services[service->get_name()] = service;
    }
}

size_t FileDesc::service_count() const
{
    return m_vector_services.size();
}

const std::string &ServiceDesc::get_fullname() const
{
    return m_name_details.m_name;
}

std::shared_ptr<ServiceDesc> FileDesc::lookup_service(uint32_t index) const
{
    return index < service_count() ? m_vector_services[index] : nullptr;
}

bool FileDesc::add_import_map(const std::string &import, const ImportInfo &import_info)
{
    std::map<std::string, ImportInfo>::const_iterator result = m_import_map.find(import);
    if (result == m_import_map.cend()) {
        m_import_map[import] = import_info;
        return true;
    }
    return false;
}

void FileDesc::update_import_map(const std::string &import, const std::shared_ptr<FileDesc> filedesc)
{
    std::map<std::string, ImportInfo>::const_iterator result = m_import_map.find(import);
    if (result != m_import_map.cend()) {
        m_import_map[import].m_filedesc = filedesc;
    }

    return;
}

Position FileDesc::get_import_position(const std::string import)
{
    return m_import_map.find(import)->second.m_import_position;
}

void FileDesc::set_import_used(const std::string import)
{
    m_import_map.find(import)->second.m_used = true;
}

void FileDesc::batch_add_import_map(bool self_import, const std::map<std::string, ImportInfo> m_import_maps)
{
    for (std::map<std::string, ImportInfo>::const_iterator iter = m_import_maps.begin();
            iter != m_import_maps.end(); ++iter) {
        if (iter->second.m_is_public) {
            m_import_map[iter->first] = iter->second;
            m_import_map[iter->first].m_is_weak = true;
            m_import_map[iter->first].m_is_public = self_import;
        }
    }
}

std::shared_ptr<FileDesc> FileDesc::lookup_import_filedesc(const std::string filename) const
{
    std::map<std::string, ImportInfo>::const_iterator result = m_import_map.find(filename);
    if (result != m_import_map.cend()) {
        return result->second.m_filedesc;
    }
    return nullptr;
}

const bool FileDesc::has_import() const
{
    return !m_import_map.empty();
}

const std::map<std::string, ImportInfo> &FileDesc::get_import_map() const
{
    return m_import_map;
}

void FileDesc::parse_complete()
{
    m_is_parser_success = true;
}

const bool FileDesc::is_complete() const
{
    return m_is_parser_success;
}

void FileDesc::add_enum(const std::shared_ptr<EnumDesc> enums)
{
    m_vector_enums.emplace_back(enums);
    std::map<std::string, std::shared_ptr<EnumDesc>>::const_iterator result = m_map_enums.find(enums->get_fullname());
    if (result != m_map_enums.cend()) {
        return;
    }
    m_map_enums[enums->get_fullname()] = enums;
}

size_t FileDesc::enum_count() const
{
    return m_vector_enums.size();
}

std::shared_ptr<EnumDesc> FileDesc::lookup_enum(uint32_t index) const
{
    return index < enum_count() ? m_vector_enums[index] : nullptr;
}

void FileDesc::add_oneof(const std::shared_ptr<OneofDesc> oneof)
{
    m_vector_oneof.emplace_back(oneof);
    std::map<std::string, std::shared_ptr<OneofDesc>>::const_iterator result = m_map_oneof.find(oneof->get_fullname());
    if (result == m_map_oneof.cend()) {
        m_map_oneof[oneof->get_fullname()] = oneof;
    }
}

size_t FileDesc::oneof_count() const
{
    return m_vector_oneof.size();
}

std::shared_ptr<OneofDesc> FileDesc::lookup_oneof(uint32_t index) const
{
    return index < oneof_count() ? m_vector_oneof[index] : nullptr;
}

std::shared_ptr<OneofDesc> FileDesc::lookup_oneof(bool is_import, const std::string filename,
    const std::string name) const
{
    if (is_import) {
        auto result = lookup_import_filedesc(filename);
        if (result == nullptr) {
            return nullptr;
        }
        return result->lookup_oneof(false, filename, name);
    } else {
        auto re = m_map_oneof.find(name);
        if (re != m_map_oneof.cend()) {
            return re->second;
        }
    }
    return nullptr;
}

// MethodDesc
bool MethodDesc::is_stream(MethodDesc::FieldType type) const
{
    return m_field_info[type].is_stream;
}

void MethodDesc::set_field_name(MethodDesc::FieldType type, const IdentifierInfo &details, bool is_stream)
{
    m_field_info[type].details = details;
    m_field_info[type].is_stream = is_stream;
}

const std::string &MethodDesc::get_field_name(MethodDesc::FieldType type) const
{
    return m_field_info[type].details.m_name;
}

const Position &MethodDesc::get_position(MethodDesc::FieldType type) const
{
    return m_field_info[type].details.m_position;
}

void MethodDesc::set_async(const bool is_async)
{
    m_is_async = is_async;
}

bool MethodDesc::is_async() const
{
    return m_is_async;
}

const std::string &MethodDesc::get_package(MethodDesc::FieldType type) const
{
    return m_field_info[type].defiened_package;
}

const std::string &MethodDesc::get_defined_file_name(MethodDesc::FieldType type) const
{
    return m_field_info[type].defined_file_name;
}

bool MethodDesc::is_import(MethodDesc::FieldType type) const
{
    return m_field_info[type].is_import;
}

void MethodDesc::update_name(MethodDesc::FieldType type, const std::string package_name,
    const std::string defined_name, bool is_import, const std::string defined_file_name)
{
    m_field_info[type].defiened_package = package_name;
    m_field_info[type].details.m_name = defined_name;
    m_field_info[type].is_import = is_import;
    m_field_info[type].defined_file_name = defined_file_name;
}

void MethodDesc::update_has_raw(FieldType type, bool has_raw)
{
    m_field_info[type].has_raw = has_raw;
}

bool MethodDesc::has_raw(FieldType type) const
{
    return m_field_info[type].has_raw;
}

// MapDesc
void MapDesc::set_type_name(const IdentifierInfo &key_typename, const IdentifierInfo &value_typename)
{
    m_key_typename = key_typename;
    m_value_typename = value_typename;
}

void MapDesc::set_type(enum IdlType key_type, enum IdlType value_type)
{
    m_key_type = key_type;
    m_value_type = value_type;
}

const IdentifierInfo &MapDesc::get_key_typename() const
{
    return m_key_typename;
}

const IdlType &MapDesc::get_key_type() const
{
    return m_key_type;
}

const IdentifierInfo &MapDesc::get_value_typename() const
{
    return m_value_typename;
}

const IdlType &MapDesc::get_value_type() const
{
    return m_value_type;
}

const std::string &MapDesc::get_defined_package() const
{
    return m_defined_package;
}

const std::string &MapDesc::get_definedname() const
{
    return m_value_typename.m_name;
}

void MapDesc::update_definename(const std::string filename, const std::string package_name,
                                const std::string defined_name, bool is_import)
{
    m_defined_filename = filename;
    m_defined_package = package_name;
    m_value_typename.m_name = defined_name;
    m_import = is_import;
}

bool MapDesc::is_import() const
{
    return m_import;
}

// FieldDesc
const std::string &FieldDesc::get_definedname() const
{
    return m_definedname_details.m_name;
}

const Position &FieldDesc::get_definedname_position() const
{
    return m_definedname_details.m_position;
}

const std::string &FieldDesc::get_defined_package() const
{
    return m_defined_package;
}

const std::string &FieldDesc::get_defined_filename() const
{
    return m_defined_filename;
}

void FieldDesc::update_definename(const std::string filename, const std::string package_name,
                                  const std::string defined_name, bool is_import)
{
    m_defined_filename = filename;
    m_defined_package = package_name;
    m_definedname_details.m_name = defined_name;
    m_import = is_import;
}

bool FieldDesc::is_import() const
{
    return m_import;
}

IdlType FieldDesc::get_type() const
{
    return m_type;
}

IdlType FieldDesc::get_field_type() const
{
    return m_field_type;
}

void FieldDesc::set_type(IdlType type, IdlType field_type)
{
    m_type = type;
    m_field_type = field_type;
}

bool FieldDesc::is_repeated() const
{
    return m_repeated;
}

bool FieldDesc::is_deprecated() const
{
    return m_deprecated;
}

bool FieldDesc::is_sensitive() const
{
    return m_sensitive;
}

void FieldDesc::set_array_size(uint32_t val)
{
    m_field_type = IDL_TYPE_ARRAY;
    m_array_size = val;
}

uint32_t FieldDesc::get_array_size() const
{
    return m_array_size;
}

bool FieldDesc::has_default() const
{
    return m_default_set;
}

std::string FieldDesc::get_default_value() const
{
    return m_default_value;
}

void FieldDesc::set_default_value(const std::string &str)
{
    m_default_set = true;
    m_default_value = str;
}

void FieldDesc::set_deprecated()
{
    m_deprecated = true;
}

bool FieldDesc::is_support_deprecated() const
{
    return true;
}

void FieldDesc::set_sensitive()
{
    m_sensitive = true;
}

bool FieldDesc::is_support_sensitive() const
{
    return true;
}

void FieldDesc::set_default()
{
    m_default = true;
}

bool FieldDesc::is_support_default() const
{
    if (m_repeated || m_array_size != 0 || m_type == IDL_TYPE_RAWDATA || m_default_set) {
        return false;
    }
    return true;
}

void FieldDesc::set_field_size(std::string const& field_size)
{
    m_field_size = field_size;
}

std::string FieldDesc::get_field_size() const
{
    return m_field_size;
}

void FieldDesc::set_field_offset(std::string const& field_offset)
{
    m_field_offset = field_offset;
}

std::string FieldDesc::get_field_offset() const
{
    return m_field_offset;
}

void FieldDesc::set_submap_desc(const std::shared_ptr<MapDesc> map)
{
    m_field_type = IDL_TYPE_MAP;
    m_sub_map = map;
}

std::shared_ptr<MapDesc> FieldDesc::get_submap_desc() const
{
    return m_sub_map;
}

void ServiceDesc::add_method(const std::shared_ptr<MethodDesc> method)
{
    m_method_vector.emplace_back(method);
}

size_t ServiceDesc::method_count() const
{
    return m_method_vector.size();
}

std::shared_ptr<MethodDesc> ServiceDesc::lookup_method(uint32_t index) const
{
    return index < method_count() ? m_method_vector[index] : nullptr;
}

// MessageDesc
const std::string &MessageDesc::get_fullname() const
{
    return m_fullname;
}

void MessageDesc::set_fullname(const std::string &fullname)
{
    m_fullname = fullname;
}

void MessageDesc::set_raw()
{
    m_has_raw = true;
}

bool MessageDesc::has_raw() const
{
    return m_has_raw;
}

void MessageDesc::add_field(const std::shared_ptr<FieldDesc> field)
{
    m_field_vector.emplace_back(field);
}

size_t MessageDesc::field_count() const
{
    return m_field_vector.size();
}

std::shared_ptr<FieldDesc> MessageDesc::lookup_field(uint32_t index) const
{
    return index < field_count() ? m_field_vector[index] : nullptr;
}

void MessageDesc::add_nested_message(const std::shared_ptr<MessageDesc> message)
{
    m_vector_nested_messages.emplace_back(message);
}

size_t MessageDesc::nested_message_count() const
{
    return m_vector_nested_messages.size();
}

std::shared_ptr<MessageDesc> MessageDesc::lookup_nested_message(uint32_t index) const
{
    return index < nested_message_count() ? m_vector_nested_messages[index] : nullptr;
}

void MessageDesc::add_nested_enum(std::shared_ptr<EnumDesc> enums)
{
    m_vector_nested_enums.emplace_back(enums);
}

size_t MessageDesc::nested_enum_count() const
{
    return m_vector_nested_enums.size();
}

std::shared_ptr<EnumDesc> MessageDesc::lookup_nested_enum(uint32_t index) const
{
    return index < nested_enum_count() ? m_vector_nested_enums[index] : nullptr;
}

void MessageDesc::add_nested_oneof(std::shared_ptr<OneofDesc> oneof)
{
    m_vector_nested_oneof.emplace_back(oneof);
}

size_t MessageDesc::nested_oneof_count() const
{
    return m_vector_nested_oneof.size();
}

std::shared_ptr<OneofDesc> MessageDesc::lookup_nested_oneof(uint32_t index) const
{
    return index < nested_oneof_count() ? m_vector_nested_oneof[index] : nullptr;
}

bool Symbol::is_type(SymbolType type) const
{
    return m_type == type;
}

Symbol::SymbolType Symbol::get_type() const
{
    return m_type;
}

const std::string &Symbol::get_fullname() const
{
    return m_fullname;
}

void Symbol::set_fileDesc(const std::shared_ptr<FileDesc> file)
{
    m_file = file;
}

// EnumDesc
const std::string &EnumDesc::get_fullname() const
{
    return m_fullname;
}

void EnumDesc::set_fullname(const std::string &fullname)
{
    m_fullname = fullname;
}

void EnumDesc::add_field(std::shared_ptr<EnumFieldDesc> field)
{
    m_field_vector.emplace_back(field);
}

std::shared_ptr<EnumFieldDesc> EnumDesc::lookup_field(uint32_t index) const
{
    return index < field_count() ? m_field_vector[index] : nullptr;
}

size_t EnumDesc::field_count() const
{
    return m_field_vector.size();
}

bool EnumFieldDesc::is_deprecated() const
{
    return m_deprecated;
}

void EnumFieldDesc::set_deprecated()
{
    m_deprecated = true;
}

bool EnumFieldDesc::is_sensitive() const
{
    return m_sensitive;
}

void EnumFieldDesc::set_sensitive()
{
    m_sensitive = true;
}

const int EnumDesc::get_now_field_id() const
{
    return m_now_field_id;
}

void EnumDesc::set_now_field_id(int val)
{
    m_now_field_id = val;
}

int EnumFieldDesc::get_id() const
{
    return m_id;
}

const std::string &OneofDesc::get_fullname() const
{
    return m_fullname;
}

void OneofDesc::set_fullname(const std::string &fullname)
{
    m_fullname = fullname;
}

void OneofDesc::set_raw()
{
    m_has_raw = true;
}

bool OneofDesc::has_raw() const
{
    return m_has_raw;
}

void OneofDesc::add_field(std::shared_ptr<FieldDesc> field)
{
    m_field_vector.emplace_back(field);
}

std::shared_ptr<FieldDesc> OneofDesc::lookup_field(uint32_t index) const
{
    return index < field_count() ? m_field_vector[index] : nullptr;
}

size_t OneofDesc::field_count() const
{
    return m_field_vector.size();
}

bool OptionFieldDesc::is_setting() const
{
    return m_setting;
}

void OptionFieldDesc::set_setting(bool value)
{
    m_setting = value;
}

std::string OptionFieldDesc::get_content() const
{
    return m_content;
}

void OptionFieldDesc::set_content(const std::string &content)
{
    m_content = content;
}

}