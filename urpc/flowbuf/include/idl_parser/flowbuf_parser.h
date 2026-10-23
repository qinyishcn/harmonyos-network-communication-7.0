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

#ifndef FLOWBUF_PARSER_H
#define FLOWBUF_PARSER_H

#include <map>
#include <vector>
#include <set>
#include <memory>
#include "flowbuf_tokenizer.h"
#include "flowbuf_descriptor.h"

namespace flowbuf {
void splice_str(std::string &str, const std::vector<std::string> list);
class FlowbufParser {
public:
    explicit FlowbufParser(FlowbufTokenizer &tokenizer)
        :m_tokenizer(tokenizer),
        m_has_error(false),
        m_is_proto(false) {}
    ~FlowbufParser() {}
    const std::string &get_error() const;
    bool has_error() const;
    bool parse_file(const std::string &filename, const std::string &outbuf, FileDesc &file);
    bool parse_idlfiles(std::vector<std::string> idl_files, std::vector<std::shared_ptr<FileDesc>> &filedescs);
    std::shared_ptr<FileDesc> parse_single_file(std::string &idl_file);
    void set_cmd_option(bool is_proto);
    void create_fb(const std::vector<std::shared_ptr<FileDesc>> filedescs,
                   const std::string &output_path);

private:
    void init_state(const std::string &filename, const std::string &outbuf);
    bool is_proto() const;
    bool skip_bomhead();
    void skip_error_block(bool first);
    std::string parse_comment();
    bool parse_syntax(FileDesc &file);
    bool parse_option();
    bool parse_package(FileDesc &file);
    bool parse_message(FileDesc &file, const std::shared_ptr<MessageDesc> parent);
    bool parse_import(FileDesc &file);
    bool parse_proto_extend();
    void parse_proto_reserved();
    bool parse_map_field(std::shared_ptr<MapDesc> mapdesc);
    template<typename T>
    bool parse_field_option(const std::shared_ptr<T> field);
    bool parse_field(const std::shared_ptr<MessageDesc> message);
    bool parse_enum(FileDesc &file, const std::shared_ptr<MessageDesc> parent);
    bool parse_enum_field(const std::shared_ptr<EnumDesc> enums);
    bool parse_oneof(FileDesc &file, const std::shared_ptr<MessageDesc> parent);
    bool parse_oneof_field(const std::shared_ptr<OneofDesc> oneof);
    bool skip_proto_option();
    bool parse_proto_option(bool statement);
    bool parse_IOStream_field(const std::shared_ptr<MessageDesc> message);
    template<typename T>
    bool parse_default(const std::shared_ptr<T> field);
    std::string parse_float_double_default(const bool is_float, const double value_d) const;
    template<typename T>
    bool parse_deprecated(const std::shared_ptr<T> field);
    template<typename T>
    bool parse_sensitive(const std::shared_ptr<T> field);
    void parse_field_type(IdlType &type, const std::string &type_name) const;
    bool parse_string(IdentifierInfo &output, const std::string &error);
    bool parse_identifier(IdentifierInfo &output, const std::string &error);
    bool parse_definedtype(IdentifierInfo &output, const std::string &error);
    bool parse_service(FileDesc &file);
    bool parse_proto_method_option();
    bool parse_method(const std::shared_ptr<ServiceDesc> service);
    void parse_customize_type(const IdentifierInfo &name_details);
    bool parse_double(double &val);
    bool parse_float(double &val);
    bool parse_integer(uint64_t &val, const uint64_t max_value, const std::string &error);

    bool parse_int(std::string &val, bool is_signed, uint64_t max_value);
    template<typename T>
    bool parse_bool(const std::shared_ptr<T> field);
    bool parse_bool_flag(const std::string &bool_flag, bool &value);
    template <class T>
    bool parse_end_with_comment(const std::shared_ptr<T> t, const std::string end_str);

    std::string splice_fullname(const std::string &parent_name, const std::string &name) const;

    bool match_text(const std::string &text);
    bool match_and_next(const std::string &text);
    bool match_token(enum TokenizerType token) const;
    bool expect_and_next(const std::string &text);

    void check_filedesc(const std::shared_ptr<FileDesc> file);
    void check_message(const std::shared_ptr<FileDesc> file);
    void check_field(const std::shared_ptr<FileDesc> file);
    inline bool is_map_key_type(IdlType type) const;
    inline bool is_array_type(IdlType type) const;
    IdlType check_field_map_value_type(const std::string &parent_name,
                                       const std::shared_ptr<FileDesc> file,
                                       const std::shared_ptr<MapDesc> field_map);
    void check_field_map_type(const std::string &parent_name,
                              const std::shared_ptr<FileDesc> file,
                              const std::shared_ptr<FieldDesc>field);
    void check_field_custom_type(const std::string &parent_name,
                                 const std::shared_ptr<FileDesc> file,
                                 const std::shared_ptr<FieldDesc> field);
    template <typename T>
    void update_field_custom_type(const std::shared_ptr<T> field,
                                  const std::shared_ptr<Symbol> symbol, bool is_import) const;
    void check_method_custom_type(const std::shared_ptr<FileDesc> file,
                                  const std::shared_ptr<MethodDesc> method,
                                  const std::string &message_name,
                                  const Position &position,
                                  MethodDesc::FieldType type);
    std::shared_ptr<Symbol> lookup_symbol_in_method(const std::shared_ptr<FileDesc> file,
                                                    const std::string &message_name);
    void check_service(const std::shared_ptr<FileDesc> file);
    void check_method(const std::shared_ptr<FileDesc> file);
    void check_import(const std::shared_ptr<FileDesc> file);
    bool parser_import_files(FileDesc &file);
    std::shared_ptr<Symbol> find_symbol(const std::string &fullname);
    std::shared_ptr<Symbol> find_custom_symbol(const std::shared_ptr<FileDesc> file,
                                               const std::string &parent_name,
                                               const std::string &definedname,
                                               const Position &position);
    std::shared_ptr<Symbol> lookup_symbol(const std::string &package,
                                          const std::string &parent_name,
                                          const std::string &definedname,
                                          const Position &position);
    std::shared_ptr<Symbol> lookup_symbol_in_self(const std::string &package,
                                                  const std::string &parent_name,
                                                  const std::string &definedname,
                                                  const Position &position, bool &self);
    bool add_symbol(const std::string &fullname, const std::shared_ptr<Symbol> symbol);
    void check_enum(const std::shared_ptr<FileDesc> file);
    void check_enum_field(const std::shared_ptr<FileDesc> file);
    void check_enum_default(const std::string &parent_name,
                            const std::shared_ptr<FieldDesc> field);
    void check_oneof(const std::shared_ptr<FileDesc> file);
    void check_oneof_field(const std::shared_ptr<FileDesc> file);

    template <class T>
    bool check_has_rawdata(const std::shared_ptr<FileDesc> filedesc,
                           const std::shared_ptr<T> t, std::set<std::string>& s);

    void check_raw(const std::shared_ptr<FileDesc> file);
    void add_error(int line, int column, const std::string &error);
    void add_warning(int line, int column, const std::string &error);
    template <class T>
    void check_top_errors(const std::shared_ptr<T> t, const std::shared_ptr<FileDesc> file, const std::string fullname);
    template <class T>
    void check_second_errors(const std::shared_ptr<T> t, const std::shared_ptr<FileDesc> file,
                             const std::string fullname, const std::string top_name);

    FlowbufTokenizer &m_tokenizer;
    std::string m_idlname;
    std::string m_errors;
    bool m_has_error;
    bool m_is_proto;
    std::vector<std::string> parser_linked;
    std::map<std::string, std::shared_ptr<Symbol>> m_symbol_table;
    std::map<std::string, std::shared_ptr<FileDesc>> m_file_table;
};
}
#endif  // FLOWBUF_PARSER_H