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

#ifndef FLOWBUF_DESCRIPTOR_H
#define FLOWBUF_DESCRIPTOR_H

#include <map>
#include <vector>
#include <string>
#include <memory>
#include <set>

namespace flowbuf {
class FileDesc;

enum IdlType {
    IDL_TYPE_BOOL = 1,
    IDL_TYPE_INT8,
    IDL_TYPE_UINT8,
    IDL_TYPE_INT16,
    IDL_TYPE_UINT16,
    IDL_TYPE_INT32,
    IDL_TYPE_UINT32,
    IDL_TYPE_INT64,
    IDL_TYPE_UINT64,
    IDL_TYPE_FLOAT,
    IDL_TYPE_DOUBLE,
    IDL_TYPE_STRING,
    IDL_TYPE_ENUM,
    IDL_TYPE_MESSAGE,
    IDL_TYPE_ARRAY,
    IDL_TYPE_MAP,
    IDL_TYPE_VERTOR,
    IDL_TYPE_UNION,
    IDL_TYPE_POINT,
    IDL_TYPE_BYTES,
    IDL_TYPE_RAWDATA,
    IDL_TYPE_IOSTREAM,
    // User-defined idl types, such as message AAA or enum BBB, etc., where AAA and BBB are custom types
    IDL_TYPE_CUSTOM,
    IDL_MAX_TYPE,
};

inline bool is_scalar_type(IdlType type)
{
    return type < IDL_TYPE_STRING;
}

struct Position {
    int m_line;
    int m_column;
};

struct IdentifierInfo {
    std::string m_name;
    Position m_position;
};

class MapDesc {
public:
    void set_type_name(const IdentifierInfo &key_typename, const IdentifierInfo &value_typename);
    void set_type(enum IdlType key_type, enum IdlType value_type);
    const IdentifierInfo &get_key_typename() const;
    const IdentifierInfo &get_value_typename() const;
    const IdlType &get_key_type() const;
    const IdlType &get_value_type() const;
    const std::string &get_defined_package() const;
    const std::string &get_definedname() const;
    void update_definename(const std::string filename, const std::string package_name,
                           const std::string defined_name, bool is_import);
    bool is_import() const;
private:
    enum IdlType m_key_type;
    enum IdlType m_value_type;
    IdentifierInfo m_key_typename;
    IdentifierInfo m_value_typename;
    std::string m_defined_filename;
    std::string m_defined_package;
    bool m_import;
};

class BaseDesc {
public:
    explicit BaseDesc(const IdentifierInfo &info)
        :m_name_details(info) {}
    virtual ~BaseDesc() {};
    const std::string &get_name() const;
    void set_name(const std::string &name);
    const Position &get_name_position() const;
    void set_comment_front(const std::string &comment);
    const std::string &get_comment_front() const;
    void set_comment_end(const std::string &comment);
    const std::string &get_comment_end() const;
    void set_comment_sub(const std::string &comment);
    const std::string &get_comment_sub() const;
    virtual bool is_support_deprecated() const;
    virtual bool is_support_sensitive() const;
    virtual bool is_support_default() const;
    virtual IdlType get_type() const;
    virtual void set_default_value(const std::string &str);
protected:
    IdentifierInfo m_name_details;
    std::string m_comment_front;
    std::string m_comment_end;
    std::string m_comment_sub;
};

class FieldDesc : public BaseDesc {
public:
    FieldDesc(const IdentifierInfo &name_details, const IdentifierInfo &definedname_details,
              bool repeated, IdlType type)
        :BaseDesc(name_details),
        m_definedname_details(definedname_details),
        m_defined_filename(""),
        m_import(false),
        m_repeated(repeated),
        m_deprecated(false),
        m_sensitive(false),
        m_default(false),
        m_type(type),
        m_field_type(type),
        m_array_size(0),
        m_default_set(0) {
            if (repeated) {
                m_field_type = IDL_TYPE_VERTOR;
            }
        }

    const std::string &get_definedname() const;
    const Position &get_definedname_position() const;
    const std::string &get_defined_package() const;
    const std::string &get_defined_filename() const;
    void update_definename(const std::string filename, const std::string package_name,
                           const std::string defined_name, bool is_import);
    bool is_import() const;
    void set_type(IdlType type, IdlType field_type);
    IdlType get_type() const override;
    IdlType get_field_type() const;
    bool is_repeated() const;
    bool is_deprecated() const;
    bool is_sensitive() const;
    void set_array_size(uint32_t val);
    uint32_t get_array_size() const;

    void set_submap_desc(const std::shared_ptr<MapDesc> map);
    std::shared_ptr<MapDesc> get_submap_desc() const;
    bool has_default() const;
    std::string get_default_value() const;
    void set_default_value(const std::string &str) override;
    void set_deprecated();
    bool is_support_deprecated() const override;
    void set_sensitive();
    bool is_support_sensitive() const override;
    void set_default();
    bool is_support_default() const override;
    void set_field_size(std::string const& field_size);
    std::string get_field_size() const;
    void set_field_offset(std::string const& field_offset);
    std::string get_field_offset() const;

private:
    IdentifierInfo m_definedname_details;
    std::string m_defined_package;
    std::string m_defined_filename;
    bool m_import;
    bool m_repeated;
    bool m_deprecated;
    bool m_sensitive;
    bool m_default;
    enum IdlType m_type;
    enum IdlType m_field_type;
    uint32_t m_array_size;
    bool m_default_set;
    std::string m_default_value;
    std::shared_ptr<MapDesc> m_sub_map;
    std::string m_field_size;
    std::string m_field_offset;
};

class EnumFieldDesc : public BaseDesc {
public:
    EnumFieldDesc(const IdentifierInfo &name_details, int id)
        :BaseDesc(name_details),
        m_id(id),
        m_deprecated(false),
        m_sensitive(false) {}

    int get_id() const;
    bool is_deprecated() const;
    void set_deprecated();
    bool is_sensitive() const;
    void set_sensitive();
private:
    int m_id;
    bool m_deprecated;
    bool m_sensitive;
};

class EnumDesc : public BaseDesc {
public:
    explicit EnumDesc(const IdentifierInfo &info)
        :BaseDesc(info),
        m_now_field_id(0) {}

    const std::string &get_fullname() const;
    void set_fullname(const std::string &fullname);
    const int get_now_field_id() const;
    void set_now_field_id(int val);

    void add_field(std::shared_ptr<EnumFieldDesc> field);
    size_t field_count() const;
    std::shared_ptr<EnumFieldDesc> lookup_field(uint32_t index) const;

private:
    std::string m_fullname;
    int m_now_field_id;

    // A collection with all enum fields
    std::vector<std::shared_ptr<EnumFieldDesc>> m_field_vector;
};

class OneofDesc : public BaseDesc {
public:
    explicit OneofDesc(const IdentifierInfo &info)
        :BaseDesc(info),
        m_has_raw(false) {}
    const std::string &get_fullname() const;
    void set_fullname(const std::string &fullname);
    void set_raw();
    bool has_raw() const;

    void add_field(std::shared_ptr<FieldDesc> field);
    size_t field_count() const;
    std::shared_ptr<FieldDesc> lookup_field(uint32_t index) const;

private:
    std::string m_fullname;
    bool m_has_raw;

    // A collection with all oneof fields
    std::vector<std::shared_ptr<FieldDesc>> m_field_vector;
};

class MessageDesc : public BaseDesc {
public:
    explicit MessageDesc(const IdentifierInfo &info)
        :BaseDesc(info),
        m_has_raw(false) {}

    const std::string &get_fullname() const;
    void set_fullname(const std::string &fullname);
    void set_raw();
    bool has_raw() const;

    void add_field(const std::shared_ptr<FieldDesc> field);
    size_t field_count() const;
    std::shared_ptr<FieldDesc> lookup_field(uint32_t index) const;

    void add_nested_message(const std::shared_ptr<MessageDesc> message);
    size_t nested_message_count() const;
    std::shared_ptr<MessageDesc> lookup_nested_message(uint32_t index) const;

    void add_nested_enum(std::shared_ptr<EnumDesc> enums);
    size_t nested_enum_count() const;
    std::shared_ptr<EnumDesc> lookup_nested_enum(uint32_t index) const;

    void add_nested_oneof(std::shared_ptr<OneofDesc> oneof);
    size_t nested_oneof_count() const;
    std::shared_ptr<OneofDesc> lookup_nested_oneof(uint32_t index) const;

private:
    // difference from selfname in nested definitions, e.p: fullname = parentname.selfname
    std::string m_fullname;
    bool m_has_raw;

    // A collection with all message fields
    std::vector<std::shared_ptr<FieldDesc>> m_field_vector;

    std::vector<std::shared_ptr<MessageDesc>> m_vector_nested_messages;
    std::vector<std::shared_ptr<EnumDesc>> m_vector_nested_enums;
    std::vector<std::shared_ptr<OneofDesc>> m_vector_nested_oneof;
};

class MethodDesc : public BaseDesc {
public:
    enum FieldType {
        TYPE_REQUEST = 0,
        TYPE_REPLY,
    };

    explicit MethodDesc(const IdentifierInfo &info)
        :BaseDesc(info),
        m_field_info{FieldInfo(), FieldInfo()},
        m_is_async(false) {}
    bool is_stream(FieldType type) const;
    void set_field_name(FieldType type, const IdentifierInfo &details, bool is_stream);
    const std::string &get_field_name(FieldType type) const;
    const Position &get_position(FieldType type) const;
    const std::string &get_package(FieldType type) const;
    const std::string &get_defined_file_name(FieldType type) const;
    bool is_import(FieldType type) const;
    void update_name(FieldType type, const std::string package_name, const std::string defined_name,
        bool is_import, const std::string defined_file_name);

    void set_async(const bool is_async);
    bool is_async() const;

    void update_has_raw(FieldType type, bool has_raw);
    bool has_raw(FieldType type) const;

private:
    struct FieldInfo {
        bool is_stream = false;
        bool is_import = false;
        bool has_raw = false;
        std::string defiened_package;
        std::string defined_file_name;    // file name of file in which field type is defined
        IdentifierInfo details;
    };

    FieldInfo m_field_info[2];
    bool m_is_async;
};

class ServiceDesc : public BaseDesc {
public:
    explicit ServiceDesc(const IdentifierInfo &info)
        :BaseDesc(info) {}

    void add_method(const std::shared_ptr<MethodDesc> method);
    size_t method_count() const;
    std::shared_ptr<MethodDesc> lookup_method(uint32_t index) const;
    const std::string &get_fullname() const;

private:
    // A collection with all service methods
    std::vector<std::shared_ptr<MethodDesc>> m_method_vector;
};

struct ImportInfo {
    std::shared_ptr<FileDesc> m_filedesc;
    Position m_import_position;
    std::string m_enter_name;
    bool m_is_public;
    bool m_is_weak;
    bool m_used;
    std::string m_comment_front;
    std::string m_comment_end;
};


class OptionFieldDesc : public BaseDesc {
public:
    explicit OptionFieldDesc(const IdentifierInfo &name_details)
        :BaseDesc(name_details),
        m_setting(false),
        m_content("") {}

    bool is_setting() const;
    void set_setting(bool value);
    std::string get_content() const;
    void set_content(const std::string &content);

private:
    bool m_setting;
    std::string m_content;
};

class FileDesc {
public:
    FileDesc(const std::string &name, const std::string &enter_name)
        :m_name(name),
        m_enter_name(enter_name),
        m_syntax(IdentifierInfo{"", {0, 0}}),
        m_package(IdentifierInfo{"", {0, 0}}),
        m_is_parser_success(false) {}
    ~FileDesc() {}

    const std::string &get_name(void) const;
    const std::string &get_enter_name(void) const;
    void set_path_name(const std::string &path_name);
    const std::string &get_path_name(void) const;
    void set_syntax(const std::string &syntax, const std::string &comment_f, const std::string &comment_e);
    const std::string &get_syntax(void) const;
    const std::string &get_syntax_comment_front() const;
    const std::string &get_syntax_comment_end() const;
    void set_package(const std::string &package, const std::string &comment_f, const std::string &comment_e);
    const std::string &get_package_comment_front() const;
    const std::string &get_package_comment_end() const;
    const std::string &get_package(void) const;
    void set_comment_sub(const std::string &comment);
    const std::string &get_comment_sub() const;

    void add_message(const std::shared_ptr<MessageDesc> message);
    size_t message_count() const;
    std::shared_ptr<MessageDesc> lookup_message(uint32_t index) const;
    std::shared_ptr<MessageDesc> lookup_message(bool is_import, const std::string filename,
                                                const std::string name) const;

    void add_service(const std::shared_ptr<ServiceDesc> service);
    size_t service_count() const;
    std::shared_ptr<ServiceDesc> lookup_service(uint32_t index) const;

    void update_import_map(const std::string &import, const std::shared_ptr<FileDesc> filedesc);
    bool add_import_map(const std::string &import, const ImportInfo &import_info);
    void batch_add_import_map(bool self_import, const std::map<std::string, ImportInfo> m_import_maps);
    const bool has_import() const;
    const std::map<std::string, ImportInfo> &get_import_map() const;
    std::shared_ptr<FileDesc> lookup_import_filedesc(const std::string filename) const;

    void add_import_position_map(const std::string &import, const ImportInfo &import_info);
    Position get_import_position(const std::string import);
    void set_import_used(const std::string import);

    void parse_complete();
    const bool is_complete() const;

    void add_enum(const std::shared_ptr<EnumDesc> enums);
    size_t enum_count() const;
    std::shared_ptr<EnumDesc> lookup_enum(uint32_t index) const;

    void add_oneof(const std::shared_ptr<OneofDesc> oneof);
    size_t oneof_count() const;
    std::shared_ptr<OneofDesc> lookup_oneof(uint32_t index) const;
    std::shared_ptr<OneofDesc> lookup_oneof(bool is_import, const std::string filename,
                                            const std::string name) const;

private:
    std::string m_name;
    std::string m_enter_name;
    std::string m_path_name;
    BaseDesc m_syntax;
    BaseDesc m_package;
    std::map<std::string, ImportInfo> m_import_map;
    bool m_is_parser_success;
    std::string m_comment_sub;

    std::map<std::string, std::shared_ptr<MessageDesc>> m_map_messages;
    std::vector<std::shared_ptr<MessageDesc>> m_vector_messages;

    std::map<std::string, std::shared_ptr<ServiceDesc>> m_map_services;
    std::vector<std::shared_ptr<ServiceDesc>> m_vector_services;

    std::map<std::string, std::shared_ptr<EnumDesc>> m_map_enums;
    std::vector<std::shared_ptr<EnumDesc>> m_vector_enums;

    std::map<std::string, std::shared_ptr<OneofDesc>> m_map_oneof;
    std::vector<std::shared_ptr<OneofDesc>> m_vector_oneof;
};

class Symbol {
public:
    enum SymbolType {
        TYPE_INIT = 0,
        TYPE_MESSAGE = 1,
        TYPE_FIELD = 2,
        TYPE_SERVICE = 3,
        TYPE_METHOD = 4,
        TYPE_ENUM = 5,
        TYPE_ENUM_FIELD = 6,
        TYPE_ONEOF = 7,
        TYPE_PACKAGE = 8,
    };
    Symbol(const std::string &fullname, SymbolType type) : m_fullname(fullname), m_type(type) {};
    ~Symbol() {}
    bool is_type(SymbolType type) const;
    SymbolType get_type() const;
    const std::string &get_fullname() const;
    void set_fileDesc(const std::shared_ptr<FileDesc> file);
    std::shared_ptr<FileDesc> file()
    {
        return m_file;
    }

private:
    std::string m_fullname;
    SymbolType m_type;
    std::shared_ptr<FileDesc> m_file;
};
}
#endif  // FLOWBUF_DESCRIPTOR_H
