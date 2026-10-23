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

#include <string>
#include <fstream>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <limits>
#include <cstdint>
#include <sstream>
#include <unistd.h>
#include <cstdlib>
#include <climits>
#include <algorithm>
#include <cfloat>
#ifdef _WIN32
#include <windows.h>
#include "shlwapi.h"
#endif

#include "flowbuf_parser.h"

using namespace std;

namespace flowbuf {

#define FLOWBUF_FILE_PATH "/usr/include/umdk/"
#define SYNTAX_FLOWBUF1 "flowbuf1"

#define RETURN_IF_FALSE(RESULT)        \
    if ((RESULT) != true)              \
        return false

constexpr int LEGITIMATE_NUM = 10;
constexpr char FLOWBUF_ANY_FILE[] = "flowbuf/empty.fb";
constexpr char FLOWBUF_EMPTY_FILE[] = "flowbuf/any.fb";
static const char FB_FILE_APPENDIX[] = ".fb";
static const char PROTO_FILE_APPENDIX[] = ".proto";

std::string get_pathname(const std::string &str)
{
#ifdef _WIN32
    DWORD buffer_size = MAX_PATH;
    char *pwdfull = new char[buffer_size];
    DWORD result = GetFullPathName(str.c_str(), buffer_size, pwdfull, nullptr);
    if (result > buffer_size) {
        delete[] pwdfull;
        buffer_size = result;
        pwdfull = new char[buffer_size];
        result = GetFullPathName(str.c_str(), buffer_size, pwdfull, nullptr);
    }
    if (result != 0) {
        std::string res(pwdfull);
        delete[] pwdfull;
        return res;
    }
    delete[] pwdfull;
#else
    char *resolved_path = realpath(str.c_str(), nullptr);
    if (resolved_path != nullptr) {
        std::string pwdfull(resolved_path);
        free(resolved_path);
        if (!pwdfull.empty()) {
            return pwdfull;
        }
    }
    if (str == string(FLOWBUF_EMPTY_FILE) || str == string(FLOWBUF_ANY_FILE)) {
        std::string path = FLOWBUF_FILE_PATH;
        path.append(str);
        resolved_path = realpath(path.c_str(), nullptr);
        if (resolved_path != nullptr) {
            std::string pwdfull(resolved_path);
            free(resolved_path);
            return pwdfull;
        }
    }
#endif

    return std::string();
}

bool is_absolute_path(const std::string &str)
{
    if (str.empty()) {
        return false;
    }
#ifdef _WIN32
    // the minimum path length is 3, e.g. "C:\" or "\\" + filename
    if (str.size() < 3) {
        return false;
    }
    // determine whether the path is in the form of a driver, e.g. "C:\"
    // the position of index 2 is "\" or "/"
    if (isalpha(str[0]) && str[1] == ':' && (str[2] == '\\' || str[2] == '/')) {
        return true;
    }
    // determine whether it is in the form of a network path, e.g. "\\server\share"
    if (str[0] == '\\' && str[1] == '\\') {
        return true;
    }
#else
    if (str[0] == '/') {
        return true;
    }
#endif
    return false;
}
 
std::string get_path_prefix(const std::string &import_path_name)
{
    int path_prefix_length = 0;
    for (int i = static_cast<int>(import_path_name.size() - 1); i > -1; i--) {
        if (import_path_name[i] == '/' || import_path_name[i] == '\\') {
            path_prefix_length = i + 1;
            break;
        }
    }
    return import_path_name.substr(0, path_prefix_length);
}

void FlowbufParser::init_state(const std::string &filename, const std::string &outbuf)
{
    m_tokenizer.init_input(outbuf, filename);
    m_idlname = filename;
    m_errors.clear();
}

static const std::map<std::string, IdlType> TYPE_MAP = {
    {"bool", IDL_TYPE_BOOL},
    {"int8", IDL_TYPE_INT8},
    {"uint8", IDL_TYPE_UINT8},
    {"int16", IDL_TYPE_INT16},
    {"uint16", IDL_TYPE_UINT16},
    {"int32", IDL_TYPE_INT32},
    {"uint32", IDL_TYPE_UINT32},
    {"int64", IDL_TYPE_INT64},
    {"uint64", IDL_TYPE_UINT64},
    {"float", IDL_TYPE_FLOAT},
    {"double", IDL_TYPE_DOUBLE},
    {"string", IDL_TYPE_STRING},
    {"bytes", IDL_TYPE_BYTES},
    {"raw", IDL_TYPE_RAWDATA},
    {"IOStream", IDL_TYPE_IOSTREAM},
};

static const std::map<std::string, std::string> PROTO_TO_FB_TYPE_MAP = {
    { "sint32", "int32"},
    { "sint64", "int64"},
    { "fixed32", "uint32"},
    { "fixed64", "uint64"},
    { "sfixed32", "int32"},
    { "sfixed64", "int64"},
};

bool FlowbufParser::is_proto() const
{
    return m_is_proto;
}

void FlowbufParser::add_error(int line, int column, const std::string &error)
{
    m_has_error = true;
    add_warning(line, column, error);
    return;
}

void FlowbufParser::add_warning(int line, int column, const std::string &error)
{
    std::string msg = m_idlname + ":" + std::to_string(line) + ":" +
          std::to_string(column) + ": " + error;
    std::cout << msg << std::endl;

    if (!m_errors.empty()) {
        m_errors += "\n";
    }
    m_errors += msg;
    return;
}

const std::string &FlowbufParser::get_error() const
{
    return m_errors;
}

bool FlowbufParser::skip_bomhead()
{
    RETURN_IF_FALSE(m_tokenizer.process_bomhead());
    RETURN_IF_FALSE(m_tokenizer.next());
    return true;
}

bool FlowbufParser::match_text(const std::string &text)
{
    return text.compare(m_tokenizer.current().m_text) == 0;
}

bool FlowbufParser::match_token(enum TokenizerType token) const
{
    return m_tokenizer.current().m_token == token;
}

bool FlowbufParser::match_and_next(const std::string &text)
{
    if (match_text(text)) {
        (void)m_tokenizer.next();
        return true;
    }
    return false;
}

bool FlowbufParser::expect_and_next(const std::string &text)
{
    if (match_text(text)) {
        return m_tokenizer.next();
    } else {
        std::string error = "Expected \"" + std::string(text) + "\".";
        add_error(m_tokenizer.current().m_text_line,
                  m_tokenizer.current().m_text_column, error);
        return false;
    }
}

bool FlowbufParser::parse_syntax(FileDesc &file)
{
    std::string comment_f;
    std::string comment_e;
    while (m_tokenizer.current().m_token == TOKENIZER_TYPE_COMMENT) {
        (void)comment_f.append(m_tokenizer.current().m_text + "\n");
        RETURN_IF_FALSE(m_tokenizer.next());
    }
    RETURN_IF_FALSE(expect_and_next("syntax"));
    RETURN_IF_FALSE(expect_and_next("="));
    IdentifierInfo syntax;
    RETURN_IF_FALSE(parse_string(syntax, "Expected syntax identifier."));
    if ((is_proto() && (syntax.m_name.compare("proto3") != 0 && syntax.m_name.compare("proto2") != 0)) ||
        (!is_proto() && syntax.m_name != SYNTAX_FLOWBUF1)) {
        add_error(syntax.m_position.m_line,
                  syntax.m_position.m_column,
                  "Unrecognized syntax identifier \"" + syntax.m_name + "\".");
        return false;
    }
    int line = m_tokenizer.current().m_text_line;
    RETURN_IF_FALSE(expect_and_next(";"));
    if (line == m_tokenizer.current().m_text_line &&
        m_tokenizer.current().m_token == TOKENIZER_TYPE_COMMENT) {
        (void)comment_e.append(m_tokenizer.current().m_text);
        (void)m_tokenizer.next();
    }

    file.set_syntax(syntax.m_name, comment_f, comment_e);

    return true;
}

bool FlowbufParser::parse_package(FileDesc &file)
{
    if (!file.get_package().empty()) {
        add_error(m_tokenizer.current().m_text_line,
                  m_tokenizer.current().m_text_column,
                  "Multiple package definitions.");
    }

    if (expect_and_next("package")) {
        std::string package_name;
        while (true) {
            IdentifierInfo name_details;
            RETURN_IF_FALSE(parse_identifier(name_details, "Expected identifier."));
            (void)package_name.append(name_details.m_name);
            if (match_and_next(".")) {
                (void)package_name.append(".");
            } else {
                break;
            }
        }
        int line = m_tokenizer.current().m_text_line;
        RETURN_IF_FALSE(expect_and_next(";"));
        std::string comment_e;
        if (line == m_tokenizer.current().m_text_line &&
            m_tokenizer.current().m_token == TOKENIZER_TYPE_COMMENT) {
            (void)comment_e.append(m_tokenizer.current().m_text);
            (void)m_tokenizer.next();
        }
        file.set_package(package_name, file.get_comment_sub(), comment_e);
    }
    return true;
}

void FlowbufParser::parse_proto_reserved()
{
    (void)m_tokenizer.next();
    while (!match_text(";")) {
        (void)m_tokenizer.next();
    }
    (void)m_tokenizer.next();
    return;
}

bool FlowbufParser::skip_proto_option()
{
    while (match_text("(") || match_text(".") || match_token(TOKENIZER_TYPE_IDENTIFIER) || match_text(")")) {
        (void)m_tokenizer.next();
    }

    RETURN_IF_FALSE(expect_and_next("="));
    if (match_and_next("{")) {
        for (int i = 1; i > 0;) {
            if (match_text("{")) {
                i++;
            } else if (match_text("}")) {
                i--;
            }
            (void)m_tokenizer.next();
        }
    } else {
        (void)match_and_next("-");
        (void)m_tokenizer.next();
    }
    return true;
}

bool FlowbufParser::parse_proto_option(bool statement)
{
    if (statement) {
        RETURN_IF_FALSE(expect_and_next("option"));
    }

    RETURN_IF_FALSE(skip_proto_option());
    if (statement) {
        RETURN_IF_FALSE(expect_and_next(";"));
    }
    return true;
}

bool FlowbufParser::parse_option()
{
    RETURN_IF_FALSE(expect_and_next("option"));
    if (is_proto()) {
        RETURN_IF_FALSE(skip_proto_option());
        RETURN_IF_FALSE(expect_and_next(";"));
    }
    return true;
}

bool FlowbufParser::parse_IOStream_field(const std::shared_ptr<MessageDesc> message)
{
    IdlType type;
    IdentifierInfo definedname_details;
    RETURN_IF_FALSE(parse_definedtype(definedname_details, "Expected type name."));
    parse_field_type(type, definedname_details.m_name);

    IdentifierInfo name_details;
    RETURN_IF_FALSE(parse_identifier(name_details, "Expected field name."));
    std::cout<<"--------"<<definedname_details.m_name<<std::endl;
    std::cout<<"--------"<<name_details.m_name<<std::endl;

    std::shared_ptr<FieldDesc> field = std::make_shared<FieldDesc>(name_details, definedname_details, false, type);
    message->add_field(field);

    RETURN_IF_FALSE(expect_and_next(";"));

    return true;
}

bool FlowbufParser::parse_bool_flag(const std::string &bool_flag, bool &value)
{
    if (bool_flag.compare("true") == 0) {
        value = true;
    } else if (bool_flag.compare("false") == 0) {
        value = false;
    } else {
        add_error(m_tokenizer.current().m_text_line,
                  m_tokenizer.current().m_text_column,
                  "Boolean flag must be true or false.");
        return false;
    }
    return true;
}

template <class T>
bool FlowbufParser::parse_end_with_comment(const std::shared_ptr<T> t, const std::string end_str)
{
    if (is_proto()) {
        int line = m_tokenizer.current().m_text_line;
        RETURN_IF_FALSE(expect_and_next(end_str));
        if (line == m_tokenizer.current().m_text_line &&
            m_tokenizer.current().m_token == TOKENIZER_TYPE_COMMENT) {
            t->set_comment_end(m_tokenizer.current().m_text);
            (void)m_tokenizer.next();
        }
    } else {
        RETURN_IF_FALSE(expect_and_next(end_str));
    }

    return true;
}

bool FlowbufParser::parse_message(FileDesc &file, const std::shared_ptr<MessageDesc> parent)
{
    bool result = true;
    RETURN_IF_FALSE(expect_and_next("message"));
    IdentifierInfo name_details;
    RETURN_IF_FALSE(parse_identifier(name_details, "Expected message name."));
    std::shared_ptr<MessageDesc> message = std::make_shared<MessageDesc>(name_details);
    std::string fullname = message->get_name();
    if (parent != nullptr) {
        parent->add_nested_message(message);
        fullname = splice_fullname(parent->get_fullname(), message->get_name());
        message->set_comment_front(parent->get_comment_sub());
    } else {
        message->set_comment_front(file.get_comment_sub());
    }
    message->set_fullname(fullname);
    file.add_message(message);
    RETURN_IF_FALSE(parse_end_with_comment(message, "{"));

    while (!match_text("}") || (m_tokenizer.current().m_token == TOKENIZER_TYPE_END)) {
        if (m_tokenizer.current().m_token == TOKENIZER_TYPE_END) {
            add_error(m_tokenizer.current().m_text_line,
                      m_tokenizer.current().m_text_column,
                      "Reached end of input in message definition (missing '}').");
            return false;
        }

        message->set_comment_sub(parse_comment());
        if (match_text("message")) {
            result = parse_message(file, message);
        } else if (match_text("enum")) {
            result = parse_enum(file, message);
        } else if (match_text("oneof")) {
            result = parse_oneof(file, message);
        } else if (is_proto() && match_text("option")) {
            result = parse_proto_option(true);
        } else if (is_proto() && (match_text("reserved") || match_text("extensions"))) {
            parse_proto_reserved();
        } else if (is_proto() && match_text("extend")) {
            result = parse_proto_extend();
        } else if (match_text("IOStream")) {
            result = parse_IOStream_field(message);
        } else {
            result = parse_field(message);
        }

        if (!result) {
            skip_error_block(true);
            result = true;
        }
    }
    (void)m_tokenizer.next();
    return true;
}

/*
 * Parse integers, support hexadecimal, octal, decimal
 * @param val parse value
 * @return true-success false-fail
 */
bool FlowbufParser::parse_integer(uint64_t &val, const uint64_t max_value, const std::string &error)
{
    if (match_token(TOKENIZER_TYPE_INTEGER)) {
        if (!m_tokenizer.parse_integer(val) || val > max_value) {
            add_error(m_tokenizer.current().m_text_line,
                      m_tokenizer.current().m_text_column,
                      "Integer out of range.");
            (void)m_tokenizer.next();
            return false;
        };
        (void)m_tokenizer.next();
    } else {
        add_error(m_tokenizer.current().m_text_line,
                  m_tokenizer.current().m_text_column,
                  error);
        return false;
    }
    return true;
}

/*
 * Parse double
 * @param val parse value
 * @return true-success false-fail
 */
bool FlowbufParser::parse_double(double &val)
{
    bool is_negative = false;
    if (match_and_next("-")) {
        is_negative = true;
    }
    switch (m_tokenizer.current().m_token) {
        case TOKENIZER_TYPE_INTEGER:
            uint64_t decimal_val;
            if (!m_tokenizer.parse_integer(decimal_val)) {
                add_error(m_tokenizer.current().m_text_line,
                          m_tokenizer.current().m_text_column,
                          "Integer out of range.");
                return false;
            }
            val = strtod(std::to_string(decimal_val).c_str(), nullptr);
            break;
        case TOKENIZER_TYPE_FLOAT:
            val = strtod(m_tokenizer.current().m_text.c_str(), nullptr);
            break;
        case TOKENIZER_TYPE_IDENTIFIER:
            if (match_text("inf")) {
                val = std::numeric_limits<double>::infinity();
            } else if (match_text("nan")) {
                val = std::numeric_limits<double>::quiet_NaN();
            } else {
                add_error(m_tokenizer.current().m_text_line,
                          m_tokenizer.current().m_text_column,
                          "Expected number.");
                return false;
            }
            break;
        default:
            add_error(m_tokenizer.current().m_text_line,
                      m_tokenizer.current().m_text_column,
                      "Expected number.");
            return false;
    }

    if (is_negative) {
        val = -val;
    }

    (void)m_tokenizer.next();
    return true;
}

/*
 * Parse float
 * @param val parse value
 * @return true-success false-fail
 */
bool FlowbufParser::parse_float(double &val)
{
    RETURN_IF_FALSE(parse_double(val));
    if (val >= std::numeric_limits<float>::max()) {
        val = std::numeric_limits<double>::infinity();
    }
    if (val <= std::numeric_limits<float>::quiet_NaN()) {
        val = std::numeric_limits<double>::quiet_NaN();
    }
    return true;
}

/*
 * The attribute type in the parsed object is the default value of signed int
 * @param  val parse value
 * @param  max_value   unsigned integer max value
 * @return true-success false-fail
 */
bool FlowbufParser::parse_int(std::string &val, bool is_signed, uint64_t max_value)
{
    uint64_t value;

    if (match_and_next("-")) {
        if (!is_signed) {
            add_error(m_tokenizer.current().m_text_line,
                      m_tokenizer.current().m_text_column,
                      "Unsigned field can't have negative default value.");
            return false;
        }
        ++max_value;
        val = "-";
    }

    RETURN_IF_FALSE(parse_integer(value, max_value, "Expected integer for field default value."));

    val += std::to_string(value);

    return true;
}

/*
 * The property type in the parsing object is the default value of Boolean
 * @param field field object
 * @return true-success false-fail
 */
template<typename T>
bool FlowbufParser::parse_bool(const std::shared_ptr<T> field)
{
    if (match_and_next("true")) {
        field->set_default_value("true");
    } else if (match_and_next("false")) {
        field->set_default_value("false");
    } else {
        add_error(m_tokenizer.current().m_text_line,
                  m_tokenizer.current().m_text_column,
                  "Boolean default must be true or false.");
        return false;
    }
    return true;
}

const std::map<IdlType, uint64_t> INT_MAP = {
    {IDL_TYPE_UINT8, UINT8_MAX}, {IDL_TYPE_UINT16, UINT16_MAX}, {IDL_TYPE_UINT32, UINT32_MAX},
    {IDL_TYPE_UINT64, UINT64_MAX}, {IDL_TYPE_INT8, INT8_MAX}, {IDL_TYPE_INT16, INT16_MAX},
    {IDL_TYPE_INT32, INT32_MAX}, {IDL_TYPE_INT64, INT64_MAX},
};

string FlowbufParser::parse_float_double_default(const bool is_float, const double value_d) const
{
    std::stringstream ss;
    std::string default_ft_db;
    bool out_of_precision = is_float ? abs(value_d) <= FLT_EPSILON : abs(value_d) <= DBL_EPSILON;
    if (out_of_precision) {
        return "0";
    }
    int precision = is_float ? FLT_DIG : DBL_DIG;
    ss << setprecision(precision) << setiosflags(ios::fixed) << value_d;
    default_ft_db = ss.str();
    while (default_ft_db[default_ft_db.length() - 1] == '0') {
        default_ft_db.pop_back();
    }

    return default_ft_db;
}

/*
 * Parse the default value of the property in the object, mainly for scalars
 * @param field field object
 * @return true-success false-fail
 */
template<typename T>
bool FlowbufParser::parse_default(const std::shared_ptr<T> field)
{
    if (!field->is_support_default()) {
        std::string error = "Don't support default.";
        this->add_error(m_tokenizer.current().m_text_line, m_tokenizer.current().m_text_column, error);
        return false;
    }

    IdentifierInfo str1;
    std::string val;
    double value_d;
    bool is_float = true;

    RETURN_IF_FALSE(expect_and_next("default"));
    RETURN_IF_FALSE(expect_and_next("="));
    bool has_no_error = true;
    switch (field->get_type()) {
        case IDL_TYPE_UINT8:
        case IDL_TYPE_UINT16:
        case IDL_TYPE_UINT32:
        case IDL_TYPE_UINT64: {
            std::map<IdlType, uint64_t>::const_iterator iter = INT_MAP.find(field->get_type());
            if (iter != INT_MAP.cend()) {
                RETURN_IF_FALSE(parse_int(val, false, iter->second));
                field->set_default_value(val);
            }
            break;
        }
        case IDL_TYPE_INT8:
        case IDL_TYPE_INT16:
        case IDL_TYPE_INT32:
        case IDL_TYPE_INT64: {
            std::map<IdlType, uint64_t>::const_iterator it = INT_MAP.find(field->get_type());
            if (it != INT_MAP.cend()) {
                RETURN_IF_FALSE(parse_int(val, true, it->second));
                field->set_default_value(val);
            }
            break;
        }
        case IDL_TYPE_BOOL:
            RETURN_IF_FALSE(parse_bool(field));
            break;
        case IDL_TYPE_FLOAT:
            RETURN_IF_FALSE(parse_float(value_d));
            field->set_default_value(parse_float_double_default(is_float, value_d));
            break;
        case IDL_TYPE_DOUBLE:
            RETURN_IF_FALSE(parse_double(value_d));
            field->set_default_value(parse_float_double_default(!is_float, value_d));
            break;
        case IDL_TYPE_STRING:
            RETURN_IF_FALSE(parse_string(str1, "Expected string for field default value."));
            field->set_default_value(str1.m_name);
            break;
        case IDL_TYPE_CUSTOM:
            RETURN_IF_FALSE(parse_identifier(str1, "Expected identifier."));
            field->set_default_value(str1.m_name);
            break;
        case IDL_TYPE_BYTES:
            add_error(field->get_name_position().m_line, field->get_name_position().m_column,
                      "byte currently does not support default values");
            has_no_error = false;
            break;
        case IDL_TYPE_MAP:
            add_error(field->get_name_position().m_line, field->get_name_position().m_column,
                      "Map fields can't have default values.");
            has_no_error = false;
            break;
        default:
            has_no_error = false;
            break;
    }

    return has_no_error;
}

template<typename T>
bool FlowbufParser::parse_deprecated(const std::shared_ptr<T> field)
{
    if (!field->is_support_sensitive()) {
        std::string error = "Don't support deprecated.";
        add_error(m_tokenizer.current().m_text_line, m_tokenizer.current().m_text_column, error);
        return false;
    }

    RETURN_IF_FALSE(expect_and_next("deprecated"));
    RETURN_IF_FALSE(expect_and_next("="));
    if (match_text("true")) {
        (void)m_tokenizer.next();
        field->set_deprecated();
    } else if (match_text("false")) {
        (void)m_tokenizer.next();
    } else {
        std::string error = "Expected \"boolean Value\".";
        add_error(m_tokenizer.current().m_text_line, m_tokenizer.current().m_text_column, error);
        return false;
    }

    return true;
}

template<typename T>
bool FlowbufParser::parse_sensitive(const std::shared_ptr<T> field)
{
    if (!field->is_support_sensitive()) {
        std::string error = "Don't support sensitive.";
        add_error(m_tokenizer.current().m_text_line, m_tokenizer.current().m_text_column, error);
        return false;
    }

    RETURN_IF_FALSE(expect_and_next("sensitive"));
    RETURN_IF_FALSE(expect_and_next("="));
    if (match_text("true")) {
        (void)m_tokenizer.next();
        field->set_sensitive();
    } else if (match_text("false")) {
        (void)m_tokenizer.next();
    } else {
        std::string error = "Expected \"boolean Value\".";
        add_error(m_tokenizer.current().m_text_line, m_tokenizer.current().m_text_column, error);
        return false;
    }

    return true;
}

bool FlowbufParser::parse_map_field(std::shared_ptr<MapDesc> mapdesc)
{
    RETURN_IF_FALSE(expect_and_next("<"));
    IdentifierInfo keyname;
    RETURN_IF_FALSE(parse_definedtype(keyname, "Expected key name."));
    RETURN_IF_FALSE(expect_and_next(","));
    IdentifierInfo valuename;
    RETURN_IF_FALSE(parse_definedtype(valuename, "Expected value name."));
    RETURN_IF_FALSE(expect_and_next(">"));

    mapdesc->set_type_name(keyname, valuename);
    return true;
}

template<typename T>
bool FlowbufParser::parse_field_option(const std::shared_ptr<T> field)
{
    do {
        if (match_text("default")) {
            RETURN_IF_FALSE(parse_default(field));
        } else if (match_text("deprecated")) {
            RETURN_IF_FALSE(parse_deprecated(field));
        } else if (match_text("sensitive")) {
            RETURN_IF_FALSE(parse_sensitive(field));
        }  else if (is_proto()) {
            RETURN_IF_FALSE(parse_proto_option(false));
        } else {
            std::string error = "Expected option identifier.";
            add_error(m_tokenizer.current().m_text_line, m_tokenizer.current().m_text_column, error);
            return false;
        }
    } while (match_and_next(","));

    RETURN_IF_FALSE(expect_and_next("]"));
    return true;
}

bool FlowbufParser::parse_field(const std::shared_ptr<MessageDesc> message)
{
    bool repeated = false;
    bool ismap = false;
    IdlType type;
    std::shared_ptr<MapDesc> mapdesc = std::make_shared<MapDesc>();

    if (match_and_next("repeated")) {
        repeated = true;
    } else if (is_proto()) {
        if (!match_and_next("optional")) {
            (void)match_and_next("required");
        }
    }

    IdentifierInfo definedname_details;
    RETURN_IF_FALSE(parse_definedtype(definedname_details, "Expected type name."));
    parse_field_type(type, definedname_details.m_name);

    if (definedname_details.m_name.compare("map") == 0) {
        if (match_text("<")) {
            type = IDL_TYPE_MAP;
            RETURN_IF_FALSE(parse_map_field(mapdesc));
            ismap = true;
        }
    }

    char next = m_tokenizer.current_char();
    IdentifierInfo name_details;
    RETURN_IF_FALSE(parse_identifier(name_details, "Expected field name."));
    std::shared_ptr<FieldDesc> field = std::make_shared<FieldDesc>(name_details, definedname_details,
                                                                   repeated, type);
    field->set_comment_front(message->get_comment_sub());
    message->add_field(field);
    if (ismap) {
        field->set_submap_desc(mapdesc);
    }

    if (is_proto()) {
        uint64_t val;
        RETURN_IF_FALSE(expect_and_next("="));
        RETURN_IF_FALSE(parse_integer(val, UINT32_MAX, "Missing field number in proto."));
    } else if (next == '[') {
        // need parser integer max value is uint32
        (void)m_tokenizer.next();
        uint64_t val;
        RETURN_IF_FALSE(parse_integer(val, UINT32_MAX, "Expected integer for array size."));
        field->set_array_size(static_cast<uint32_t>(val));
        RETURN_IF_FALSE(expect_and_next("]"));
    }

    if (match_and_next("[")) {
        RETURN_IF_FALSE(parse_field_option(field));
    }
    RETURN_IF_FALSE(parse_end_with_comment(field, ";"));

    return true;
}

void FlowbufParser::parse_field_type(IdlType &type, const std::string &type_name) const
{
    std::map<std::string, IdlType>::const_iterator it = TYPE_MAP.find(type_name);
    if (it != TYPE_MAP.cend()) {
        type = it->second;
    } else {
        type = IDL_TYPE_CUSTOM;
    }
    return;
}

bool FlowbufParser::parse_string(IdentifierInfo &output, const std::string &error)
{
    if (match_token(TOKENIZER_TYPE_STRING)) {
        m_tokenizer.parse_string(m_tokenizer.current().m_text, output.m_name);
        output.m_position.m_line = m_tokenizer.current().m_text_line,
        output.m_position.m_column = m_tokenizer.current().m_text_column;
        (void)m_tokenizer.next();
        while (match_token(TOKENIZER_TYPE_STRING)) {
            std::string next_output;
            m_tokenizer.parse_string(m_tokenizer.current().m_text, next_output);
            (void)m_tokenizer.next();
            (void)output.m_name.append(next_output);
        }
        return true;
    } else {
        add_error(m_tokenizer.current().m_text_line,
                  m_tokenizer.current().m_text_column, error);
        return false;
    }
}

bool FlowbufParser::parse_identifier(IdentifierInfo &output, const std::string &error)
{
    if (match_token(TOKENIZER_TYPE_IDENTIFIER)) {
        output.m_name = m_tokenizer.current().m_text;
        output.m_position.m_line = m_tokenizer.current().m_text_line,
        output.m_position.m_column = m_tokenizer.current().m_text_column;
        (void)m_tokenizer.next();
    } else {
        add_error(m_tokenizer.current().m_text_line,
                  m_tokenizer.current().m_text_column, error);
        return false;
    }
    return true;
}

bool FlowbufParser::parse_definedtype(IdentifierInfo &output, const std::string &error)
{
    output.m_name.clear();
    output.m_position.m_line = m_tokenizer.current().m_text_line,
    output.m_position.m_column = m_tokenizer.current().m_text_column;

    // full path
    if (match_and_next(".")) {
        (void)output.m_name.append(".");
    }

    if (match_token(TOKENIZER_TYPE_IDENTIFIER)) {
        (void)output.m_name.append(m_tokenizer.current().m_text);
        (void)m_tokenizer.next();
        while (match_and_next(".")) {
            output.m_name = output.m_name + "." + m_tokenizer.current().m_text;
            (void)m_tokenizer.next();
        }
    } else {
        add_error(m_tokenizer.current().m_text_line,
                  m_tokenizer.current().m_text_column, error);
        return false;
    }

    if (is_proto()) {
        std::map<std::string, std::string>::const_iterator it = PROTO_TO_FB_TYPE_MAP.find(output.m_name);
        if (it != PROTO_TO_FB_TYPE_MAP.cend()) {
            output.m_name = it->second;
        }
    }

    return true;
}

std::string FlowbufParser::parse_comment()
{
    std::string subcomment;
    while (m_tokenizer.current().m_token == TOKENIZER_TYPE_COMMENT) {
        (void)subcomment.append(m_tokenizer.current().m_text + "\n");
        (void)m_tokenizer.next();
    }
    return subcomment;
}

bool FlowbufParser::parse_service(FileDesc &file)
{
    RETURN_IF_FALSE(expect_and_next("service"));
    IdentifierInfo name_details;
    RETURN_IF_FALSE(parse_identifier(name_details, "Expected service name."));
    std::shared_ptr<ServiceDesc> service = std::make_shared<ServiceDesc>(name_details);
    service->set_comment_front(file.get_comment_sub());
    bool result = true;
    file.add_service(service);
    RETURN_IF_FALSE(parse_end_with_comment(service, "{"));
    while (!match_text("}") || (m_tokenizer.current().m_token == TOKENIZER_TYPE_END)) {
        if (m_tokenizer.current().m_token == TOKENIZER_TYPE_END) {
            add_error(m_tokenizer.current().m_text_line,
                      m_tokenizer.current().m_text_column,
                      "Reached end of input in service definition (missing '}').");
            return false;
        }

        service->set_comment_sub(parse_comment());
        if (is_proto() && match_text("option")) {
            result = parse_proto_option(true);
        } else {
            result = parse_method(service);
        }

        if (!result) {
            skip_error_block(true);
            result = true;
        }
    }
    (void)m_tokenizer.next();
    return true;
}

/*
* parse import key
*/
bool FlowbufParser::parse_import(FileDesc &file)
{
    RETURN_IF_FALSE(expect_and_next("import"));

    bool is_public = false;
    if (m_tokenizer.current().m_text.compare("public") == 0) {
        is_public = true;
        (void)m_tokenizer.next();
    } else if (is_proto() && m_tokenizer.current().m_text.compare("weak") == 0) {
        (void)m_tokenizer.next();
    }
    IdentifierInfo import_details;
    RETURN_IF_FALSE(parse_string(import_details, "Expected a string naming the file to import."));
    auto pos = import_details.m_name.find_last_of('.');
    if (pos == string::npos) {
        add_error(m_tokenizer.current().m_text_line,
                  m_tokenizer.current().m_text_column,
                  "Error: Import file \"" + import_details.m_name + "\" not find file appendix.");
        return false;
    }
    if (is_proto()) {
        if (import_details.m_name.substr(pos) != PROTO_FILE_APPENDIX) {
            add_error(m_tokenizer.current().m_text_line,
                      m_tokenizer.current().m_text_column,
                      "Error: Import file \"" + import_details.m_name + "\" appendix wrong.");
            return false;
        }
    } else if (import_details.m_name.substr(pos) != FB_FILE_APPENDIX) {
        add_error(m_tokenizer.current().m_text_line,
                  m_tokenizer.current().m_text_column,
                  "Error: Import file \"" + import_details.m_name + "\" appendix wrong.");
        return false;
    }
    std::string idl_file = get_pathname(import_details.m_name);
    if ((idl_file.empty() && !is_absolute_path(import_details.m_name)) ||
         import_details.m_name == FLOWBUF_EMPTY_FILE || import_details.m_name == FLOWBUF_ANY_FILE) {
        std::string import_path_name = file.get_path_name();
        std::string tem = import_details.m_name;
        import_details.m_name = get_path_prefix(import_path_name) + import_details.m_name;
        idl_file = get_pathname(import_details.m_name);
        if (idl_file.empty() && (tem == FLOWBUF_EMPTY_FILE || tem == FLOWBUF_ANY_FILE)) {
            idl_file = get_pathname(tem);
            import_details.m_name = idl_file;
        }
    }
    if (idl_file.empty()) {
        add_error(m_tokenizer.current().m_text_line,
                  m_tokenizer.current().m_text_column,
                  "Import \"" + import_details.m_name + "\" open failed.");
        return false;
    }

    ImportInfo import_info;
    import_info.m_filedesc = nullptr;
    import_info.m_import_position = import_details.m_position;
    import_info.m_enter_name = import_details.m_name;
    import_info.m_is_public = is_public;
    import_info.m_is_weak = false;
    import_info.m_used = false;
    import_info.m_comment_front = file.get_comment_sub();

    int line = m_tokenizer.current().m_text_line;
    RETURN_IF_FALSE(expect_and_next(";"));
    if (line == m_tokenizer.current().m_text_line &&
        m_tokenizer.current().m_token == TOKENIZER_TYPE_COMMENT) {
        import_info.m_comment_end = m_tokenizer.current().m_text;
        (void)m_tokenizer.next();
    }
    if (!file.add_import_map(idl_file, import_info)) {
        add_error(m_tokenizer.current().m_text_line,
                  m_tokenizer.current().m_text_column,
                  "Import \"" + import_details.m_name + "\" was listed twice.");
        return false;
    }
    return true;
}

/*
 * parse enum type
 */
bool FlowbufParser::parse_enum(FileDesc &file, const std::shared_ptr<MessageDesc> parent)
{
    RETURN_IF_FALSE(expect_and_next("enum"));
    IdentifierInfo name_details;
    RETURN_IF_FALSE(parse_identifier(name_details, "Expected enum name."));
    std::shared_ptr<EnumDesc> enums = std::make_shared<EnumDesc>(name_details);
    std::string fullname = enums->get_name();
    if (parent != nullptr) {
        parent->add_nested_enum(enums);
        fullname = splice_fullname(parent->get_fullname(), enums->get_name());
        enums->set_comment_front(parent->get_comment_sub());
    } else {
        enums->set_comment_front(file.get_comment_sub());
    }
    enums->set_fullname(fullname);
    file.add_enum(enums);
    RETURN_IF_FALSE(parse_end_with_comment(enums, "{"));

    bool result = true;
    while (!match_text("}") || (m_tokenizer.current().m_token == TOKENIZER_TYPE_END)) {
        if (m_tokenizer.current().m_token == TOKENIZER_TYPE_END) {
            add_error(m_tokenizer.current().m_text_line,
                      m_tokenizer.current().m_text_column,
                      "Reached end of input in enum definition (missing '}').");
            return false;
        }

        enums->set_comment_sub(parse_comment());
        if (is_proto() && match_text("reserved")) {
            (void)m_tokenizer.next();
            while (!match_text(";")) {
                (void)m_tokenizer.next();
            }
            (void)m_tokenizer.next();
        } else if (is_proto() && match_text("option")) {
            result = parse_proto_option(true);
        } else {
            result = parse_enum_field(enums);
        }

        if (!result) {
            skip_error_block(true);
            result = true;
        }
    }
    (void)m_tokenizer.next();
    return true;
}

bool FlowbufParser::parse_enum_field(const std::shared_ptr<EnumDesc> enums)
{
    IdentifierInfo name_details;
    std::string val;
    int id;

    RETURN_IF_FALSE(parse_identifier(name_details, "Expected field name."));
    if (name_details.m_name == enums->get_name()) {
        add_error(m_tokenizer.current().m_text_line,
                  m_tokenizer.current().m_text_column,
                  "\"" + name_details.m_name + "\" is already defined in \"" +
                  enums->get_name() + "\"");
        return false;
    }

    char *after_num;
    if (enums->field_count() == 0) {
        RETURN_IF_FALSE(expect_and_next("="));
        RETURN_IF_FALSE(parse_int(val, true, INT32_MAX));
        id = static_cast<int>(strtol(val.c_str(), &after_num, LEGITIMATE_NUM));
    } else if (match_and_next("=")) {
        RETURN_IF_FALSE(parse_int(val, true, INT32_MAX));
        id = static_cast<int>(strtol(val.c_str(), &after_num, LEGITIMATE_NUM));
    } else {
        id = enums->get_now_field_id() + 1;
    }

    enums->set_now_field_id(id);
    std::shared_ptr<EnumFieldDesc> enum_field = std::make_shared<EnumFieldDesc>(name_details, id);
    enum_field->set_comment_front(enums->get_comment_sub());

    if (match_and_next("[")) {
        RETURN_IF_FALSE(parse_field_option(enum_field));
    }

    RETURN_IF_FALSE(parse_end_with_comment(enum_field, ";"));

    enums->add_field(enum_field);
    return true;
}

/*
 * parse enum type
 */
bool FlowbufParser::parse_oneof(FileDesc &file, const std::shared_ptr<MessageDesc> parent)
{
    RETURN_IF_FALSE(expect_and_next("oneof"));
    IdentifierInfo name_details;
    RETURN_IF_FALSE(parse_identifier(name_details, "Expected oneof name."));
    std::shared_ptr<OneofDesc> oneof = std::make_shared<OneofDesc>(name_details);
    std::string fullname = oneof->get_name();
    if (parent != nullptr) {
        parent->add_nested_oneof(oneof);
        fullname = splice_fullname(parent->get_fullname(), oneof->get_name());
        oneof->set_comment_front(parent->get_comment_sub());
    } else {
        oneof->set_comment_front(file.get_comment_sub());
    }
    oneof->set_fullname(fullname);
    file.add_oneof(oneof);
    RETURN_IF_FALSE(parse_end_with_comment(oneof, "{"));

    bool result = true;
    while (!match_text("}") || (m_tokenizer.current().m_token == TOKENIZER_TYPE_END)) {
        if (m_tokenizer.current().m_token == TOKENIZER_TYPE_END) {
            add_error(m_tokenizer.current().m_text_line,
                      m_tokenizer.current().m_text_column,
                      "Reached end of input in enum definition (missing '}').");
            return false;
        }

        oneof->set_comment_sub(parse_comment());
        if (is_proto() && match_text("option")) {
            result = parse_proto_option(true);
        } else {
            result = parse_oneof_field(oneof);
        }

        if (!result) {
            skip_error_block(true);
            result = true;
        }
    }
    if (is_proto() && parent != nullptr) {
        IdentifierInfo defind_details = name_details;
        (void)name_details.m_name.append("0");
        std::shared_ptr<FieldDesc> field = std::make_shared<FieldDesc>(name_details, defind_details,
                                                                       false, IDL_TYPE_CUSTOM);
        parent->add_field(field);
    }
    (void)m_tokenizer.next();
    return true;
}

bool FlowbufParser::parse_oneof_field(const std::shared_ptr<OneofDesc> oneof)
{
    if (is_proto()) {
        if (!match_and_next("optional")) {
            (void)match_and_next("required");
        }
    }

    IdlType type;
    IdentifierInfo definedname_details;
    RETURN_IF_FALSE(parse_definedtype(definedname_details, "Expected type name."));
    parse_field_type(type, definedname_details.m_name);

    char next = m_tokenizer.current_char();
    IdentifierInfo name_details;
    RETURN_IF_FALSE(parse_identifier(name_details, "Expected field name."));
    std::shared_ptr<FieldDesc> field = std::make_shared<FieldDesc>(name_details, definedname_details,
                                                                   false, type);
    field->set_comment_front(oneof->get_comment_sub());
    oneof->add_field(field);
    if (is_proto()) {
        uint64_t val;
        RETURN_IF_FALSE(expect_and_next("="));
        RETURN_IF_FALSE(parse_integer(val, UINT32_MAX, "Missing field number in proto."));
    } else if (next == '[') {
        // need parser integer max value is uint32
        (void)m_tokenizer.next();
        uint64_t val;
        RETURN_IF_FALSE(parse_integer(val, UINT32_MAX, "Expected integer for array size."));
        field->set_array_size(static_cast<uint32_t>(val));
        RETURN_IF_FALSE(expect_and_next("]"));
    }

    if (match_and_next("[")) {
        RETURN_IF_FALSE(parse_field_option(field));
    }
    RETURN_IF_FALSE(parse_end_with_comment(field, ";"));

    return true;
}

void FlowbufParser::parse_customize_type(const IdentifierInfo &name_details)
{
    IdlType type;
    parse_field_type(type, name_details.m_name);
    if (type != IDL_TYPE_CUSTOM) {
        add_error(name_details.m_position.m_line,
                  name_details.m_position.m_column,
                  "Expected message type.");
    }
}

bool FlowbufParser::parse_proto_method_option()
{
    bool result = true;
    while (!match_text("}") || (m_tokenizer.current().m_token == TOKENIZER_TYPE_END)) {
        if (m_tokenizer.current().m_token == TOKENIZER_TYPE_END) {
            add_error(m_tokenizer.current().m_text_line,
                      m_tokenizer.current().m_text_column,
                      "Reached end of input in service definition (missing '}').");
            return false;
        }

        if (!match_and_next(";")) {
            result = parse_proto_option(true);
        }

        if (!result) {
            skip_error_block(true);
            result = true;
        }
    }
    (void)m_tokenizer.next();
    return true;
}

bool FlowbufParser::parse_method(const std::shared_ptr<ServiceDesc>service)
{
    bool is_stream = false;
    RETURN_IF_FALSE(expect_and_next("rpc"));
    IdentifierInfo name_details;
    RETURN_IF_FALSE(parse_identifier(name_details, "Expected method name."));
    std::shared_ptr<MethodDesc> method = std::make_shared<MethodDesc>(name_details);
    method->set_comment_front(service->get_comment_sub());
    service->add_method(method);
    RETURN_IF_FALSE(expect_and_next("("));
    if (match_and_next("stream")) {
        is_stream = true;
    }

    IdentifierInfo request_details;
    RETURN_IF_FALSE(parse_definedtype(request_details, "Expected request message name."));
    parse_customize_type(request_details);
    method->set_field_name(MethodDesc::TYPE_REQUEST, request_details, is_stream);

    RETURN_IF_FALSE(expect_and_next(")"));
    RETURN_IF_FALSE(expect_and_next("returns"));
    RETURN_IF_FALSE(expect_and_next("("));
    is_stream = false;
    if (match_and_next("stream")) {
        is_stream = true;
    }

    IdentifierInfo reply_details;
    RETURN_IF_FALSE(parse_definedtype(reply_details, "Expected reply message name."));
    parse_customize_type(reply_details);
    method->set_field_name(MethodDesc::TYPE_REPLY, reply_details, is_stream);
    RETURN_IF_FALSE(expect_and_next(")"));

    if (is_proto() && match_and_next("{")) {
        int line = m_tokenizer.current().m_text_line;
        (void)parse_proto_method_option();
        (void)match_and_next(";");
        if (line == m_tokenizer.current().m_text_line &&
            m_tokenizer.current().m_token == TOKENIZER_TYPE_COMMENT) {
            method->set_comment_end(m_tokenizer.current().m_text);
            (void)m_tokenizer.next();
        }
    } else {
        if (match_and_next("async")) {
            method->set_async(true);
        }
        RETURN_IF_FALSE(parse_end_with_comment(method, ";"));
    }

    return true;
}

void FlowbufParser::skip_error_block(bool first)
{
    while (true) {
        if (m_tokenizer.current().m_token == TOKENIZER_TYPE_END) {
            return;
        } else if (first && match_and_next(";")) {
            return;
        } else if (match_and_next("}")) {
            return;
        } else if (match_and_next("{")) {
            skip_error_block(false);
        }
        (void)m_tokenizer.next();
    }
    return;
}

std::string FlowbufParser::splice_fullname(const std::string &parent_name, const std::string &name) const
{
    if (parent_name.empty()) {
        return name;
    } else {
        return parent_name + '.' + name;
    }
}

std::shared_ptr<Symbol> FlowbufParser::find_symbol(const std::string &fullname)
{
    std::map<std::string, std::shared_ptr<Symbol>>::const_iterator result = m_symbol_table.find(fullname);
    return result == m_symbol_table.cend() ? nullptr : result->second;
}

bool FlowbufParser::add_symbol(const std::string &fullname, const std::shared_ptr<Symbol> symbol)
{
    std::map<std::string, std::shared_ptr<Symbol>>::const_iterator result = m_symbol_table.find(fullname);
    if (result != m_symbol_table.cend()) {
        return false;
    }

    m_symbol_table[fullname] = symbol;
    return true;
}

template <class T>
void FlowbufParser::check_top_errors(const std::shared_ptr<T> t,
                                     const std::shared_ptr<FileDesc> file,
                                     const std::string fullname)
{
    std::shared_ptr<Symbol> pre_symbol = find_symbol(fullname);
    if (pre_symbol->file()->get_path_name().compare(file->get_path_name()) == 0) {
        add_error(t->get_name_position().m_line, t->get_name_position().m_column,
                  "\"" + t->get_name() + "\" is already defined.");
    } else {
        add_error(t->get_name_position().m_line, t->get_name_position().m_column,
                  "\"" + t->get_name() + "\" is already defined in \"" + pre_symbol->file()->get_enter_name() + "\".");
    }
}

template <class T>
void FlowbufParser::check_second_errors(const std::shared_ptr<T> t,
                                        const std::shared_ptr<FileDesc> file,
                                        const std::string fullname,
                                        const std::string top_name)
{
    std::shared_ptr<Symbol> pre_symbol = find_symbol(fullname);
    if (pre_symbol != nullptr && pre_symbol->file()->get_path_name().compare(file->get_path_name()) == 0) {
        std::string result = splice_fullname(file->get_package(), top_name);
        add_error(t->get_name_position().m_line,
                  t->get_name_position().m_column,
                  "\"" + t->get_name() + "\" is already defined in \"" +
                  result + "\".");
    } else {
        add_error(t->get_name_position().m_line,
                  t->get_name_position().m_column,
                  "\"" + t->get_name() + "\" is already defined in \"" +
                  pre_symbol->file()->get_enter_name() + "\".");
    }
}


void FlowbufParser::check_message(const std::shared_ptr<FileDesc> file)
{
    auto message_size = file->message_count();
    for (uint32_t i = 0; i < message_size; i++) {
        std::shared_ptr<MessageDesc> message = file->lookup_message(i);
        std::string pathname = splice_fullname(file->get_package(), message->get_fullname());
        std::shared_ptr<Symbol> symbol = std::make_shared<Symbol>(pathname,
                                         Symbol::SymbolType::TYPE_MESSAGE);
        symbol->set_fileDesc(file);
        if (!add_symbol(pathname, symbol)) {
            check_top_errors(message, file, pathname);
        }
    }
    return;
}

void FlowbufParser::check_enum_default(const std::string &parent_name,
                                       const std::shared_ptr<FieldDesc> field)
{
    if (!field->has_default()) {
        return;
    }

    std::string definedname = parent_name + "." + field->get_default_value();
    std::shared_ptr<Symbol> symbol = find_symbol(definedname);
    if (symbol == nullptr) {
        add_error(field->get_name_position().m_line, field->get_name_position().m_column,
                  "\"" + field->get_default_value() + "\" is not defined in \"" + parent_name + "\".");
    }
}

inline bool FlowbufParser::is_map_key_type(IdlType type) const
{
    return (type == IDL_TYPE_BOOL || type == IDL_TYPE_STRING || type == IDL_TYPE_INT8 || type == IDL_TYPE_UINT8 ||
            type == IDL_TYPE_INT16 || type == IDL_TYPE_UINT16 || type == IDL_TYPE_INT32 || type == IDL_TYPE_UINT32 ||
            type == IDL_TYPE_INT64 || type == IDL_TYPE_UINT64);
}

inline bool FlowbufParser::is_array_type(IdlType type) const
{
    return (type == IDL_TYPE_BOOL || type == IDL_TYPE_INT8 || type == IDL_TYPE_UINT8 || type == IDL_TYPE_INT16 ||
            type == IDL_TYPE_UINT16 || type == IDL_TYPE_INT32 || type == IDL_TYPE_UINT32 || type == IDL_TYPE_INT64 ||
            type == IDL_TYPE_UINT64 || type == IDL_TYPE_FLOAT || type == IDL_TYPE_DOUBLE);
}

IdlType FlowbufParser::check_field_map_value_type(const std::string &parent_name,
                                                  const std::shared_ptr<FileDesc> file,
                                                  const std::shared_ptr<MapDesc> field_map)
{
    IdlType value_type;
    parse_field_type(value_type, field_map->get_value_typename().m_name);
    if (value_type != IDL_TYPE_CUSTOM) {
        return value_type;
    }

    auto symbol = find_custom_symbol(file, parent_name,
                                     field_map->get_value_typename().m_name,
                                     field_map->get_value_typename().m_position);
    if (symbol != nullptr) {
        if (symbol->is_type(Symbol::SymbolType::TYPE_MESSAGE)) {
            value_type = IDL_TYPE_MESSAGE;
        } else if (symbol->is_type(Symbol::SymbolType::TYPE_ENUM)) {
            value_type = IDL_TYPE_ENUM;
        } else if (symbol->is_type(Symbol::SymbolType::TYPE_ONEOF)) {
            value_type = IDL_TYPE_UNION;
        }

        std::shared_ptr<FileDesc> filedesc = symbol->file();
        bool is_import = false;
        if (filedesc != nullptr) {
            if (filedesc->get_path_name().compare(file->get_path_name()) != 0) {
                is_import = true;
                file->set_import_used(filedesc->get_path_name());
            }
            update_field_custom_type(field_map, symbol, is_import);
        }
    }

    return value_type;
}

void FlowbufParser::check_field_map_type(const std::string &parent_name,
                                         const std::shared_ptr<FileDesc> file,
                                         const std::shared_ptr<FieldDesc> field)
{
    std::shared_ptr<MapDesc> field_map = field->get_submap_desc();

    IdlType key_type;
    parse_field_type(key_type, field_map->get_key_typename().m_name);
    if (!is_map_key_type(key_type)) {
        add_error(field_map->get_key_typename().m_position.m_line,
                  field_map->get_key_typename().m_position.m_column,
                  "Key in map fields must be bool, int, uint or string.");
    }

    IdlType value_type = check_field_map_value_type(parent_name, file, field_map);
    field_map->set_type(key_type, value_type);

    if (field->is_repeated()) {
        add_error(field->get_name_position().m_line,
                  field->get_name_position().m_column,
                  "Field labels repeated are not allowed on map fields.");
    }

    if (field->has_default()) {
        add_error(field->get_definedname_position().m_line,
                  field->get_definedname_position().m_column,
                  "Map can't have default values.");
    }
    return;
}

std::shared_ptr<Symbol> FlowbufParser::lookup_symbol_in_self(const std::string &package,
                                                             const std::string &parent_name,
                                                             const std::string &definedname,
                                                             const Position &position, bool &self)
{
    std::string::size_type dot_pos = definedname.find_first_of('.');
    std::string first_part_name = (dot_pos == std::string::npos) ? definedname : definedname.substr(0, dot_pos);
    std::string prev_part_name = parent_name;
    std::string fullname;
    std::shared_ptr<Symbol> symbol = nullptr;

    // defined in the parent message
    while (symbol == nullptr) {
        fullname = splice_fullname(package, prev_part_name) + '.' + first_part_name;
        symbol = find_symbol(fullname);
        if (symbol != nullptr) {
            break;
        }

        dot_pos = prev_part_name.find_last_of('.');
        if (dot_pos != std::string::npos) {
            prev_part_name = prev_part_name.substr(0, dot_pos);
        } else {
            break;
        }
    }

    if (symbol != nullptr) {
        self = true;
        fullname = splice_fullname(package, prev_part_name) + '.' + definedname;
        symbol = find_symbol(fullname);
        if (symbol == nullptr) {
            if (package.empty()) {
                add_error(position.m_line, position.m_column, "\"" + definedname + "\" is not defined.");
            } else {
                add_error(position.m_line, position.m_column,
                          "\"" + definedname + "\" is resolved to \"" + fullname + "\", which is not defined.");
            }
        }
        return symbol;
    }

    // defined in this IDL file
    fullname = splice_fullname(package, first_part_name);
    symbol = find_symbol(fullname);
    if (symbol != nullptr) {
        self = true;
        fullname = splice_fullname(package, definedname);
        symbol = find_symbol(fullname);
        if (symbol == nullptr) {
            if (package.empty()) {
                add_error(position.m_line, position.m_column, "\"" + definedname + "\" is not defined.");
            } else {
                add_error(position.m_line, position.m_column,
                          "\"" + definedname + "\" is resolved to \"" + fullname + "\", which is not defined.");
            }
        }
    }
    return symbol;
}

std::shared_ptr<Symbol> FlowbufParser::lookup_symbol(const std::string &package,
                                                     const std::string &parent_name,
                                                     const std::string &definedname,
                                                     const Position &position)
{
    // Fully-qualified name.
    if (definedname[0] == '.') {
        std::string fullname = definedname.substr(1);
        std::shared_ptr<Symbol> symbol = find_symbol(fullname);
        if (symbol == nullptr) {
            add_error(position.m_line, position.m_column, "\"" + definedname + "\" is not defined.");
        }
        return symbol;
    }

    bool self = false;
    // defined in self IDL file
    std::shared_ptr<Symbol> symbol = lookup_symbol_in_self(package, parent_name,
                                                           definedname, position, self);

    // defined in import IDL files
    if (!self) {
        symbol = find_symbol(definedname);
        std::string::size_type index = package.find(".", 0);
        while (symbol == nullptr && index != std::string::npos) {
            std::string fullname = package.substr(0, index) + '.' + definedname;
            symbol = find_symbol(fullname);
            index++;
            index = package.find(".", index);
        }
        if (symbol == nullptr) {
            add_error(position.m_line, position.m_column, "\"" + definedname + "\" is not defined.");
        }
    }

    return symbol;
}

std::shared_ptr<Symbol> FlowbufParser::find_custom_symbol(const std::shared_ptr<FileDesc> file,
                                                          const std::string &parent_name,
                                                          const std::string &definedname,
                                                          const Position &position)
{
    std::shared_ptr<Symbol> symbol = lookup_symbol(file->get_package(), parent_name, definedname, position);
    if (symbol != nullptr) {
        if (!symbol->is_type(Symbol::SymbolType::TYPE_MESSAGE) &&
            !symbol->is_type(Symbol::SymbolType::TYPE_ENUM) &&
            !symbol->is_type(Symbol::SymbolType::TYPE_ONEOF)) {
            add_error(position.m_line, position.m_column, "\"" + definedname + "\" is not defined.");
            return nullptr;
        }
        std::shared_ptr<FileDesc> filedesc = symbol->file();
        if (filedesc != nullptr && filedesc->get_path_name().compare(file->get_path_name()) != 0) {
            auto it = file->get_import_map().find(filedesc->get_path_name());
            if (it == file->get_import_map().end()) {
                add_error(position.m_line, position.m_column, "\"" + definedname + "\" is not defined.");
                return nullptr;
            }
        }
    }
    return symbol;
}

void FlowbufParser::check_field_custom_type(const std::string &parent_name,
                                            const std::shared_ptr<FileDesc> file,
                                            const std::shared_ptr<FieldDesc> field)
{
    auto symbol = find_custom_symbol(file, parent_name, field->get_definedname(),
                                     field->get_definedname_position());
    if (symbol != nullptr) {
        if (symbol->is_type(Symbol::SymbolType::TYPE_MESSAGE)) {
            field->set_type(IDL_TYPE_MESSAGE, field->is_repeated() ? IDL_TYPE_VERTOR : IDL_TYPE_MESSAGE);
            if (field->has_default()) {
                add_error(field->get_definedname_position().m_line,
                          field->get_definedname_position().m_column,
                          "Messages can't have default values.");
            }
        } else if (symbol->is_type(Symbol::SymbolType::TYPE_ENUM)) {
            field->set_type(IDL_TYPE_ENUM, field->is_repeated() ? IDL_TYPE_VERTOR : IDL_TYPE_ENUM);
            check_enum_default(symbol->get_fullname(), field);
        } else if (symbol->is_type(Symbol::SymbolType::TYPE_ONEOF)) {
            field->set_type(IDL_TYPE_UNION, field->is_repeated() ? IDL_TYPE_VERTOR : IDL_TYPE_UNION);
            if (field->has_default()) {
                add_error(field->get_definedname_position().m_line,
                          field->get_definedname_position().m_column,
                          "Union can't have default values.");
            }
        }

        std::shared_ptr<FileDesc> filedesc = symbol->file();
        bool is_import = false;
        if (filedesc != nullptr) {
            if (filedesc->get_path_name().compare(file->get_path_name()) != 0) {
                is_import = true;
                file->set_import_used(filedesc->get_path_name());
            }
            update_field_custom_type(field, symbol, is_import);
        }
    }
    return;
}

template <typename T>
void FlowbufParser::update_field_custom_type(const std::shared_ptr<T> field,
                                             const std::shared_ptr<Symbol> symbol, bool is_import) const
{
    std::shared_ptr<FileDesc> filedesc = symbol->file();

    std::string package_name = filedesc->get_package();
    std::string defined_name = symbol->get_fullname();
    if (!package_name.empty()) {
        defined_name = symbol->get_fullname().substr(package_name.size() + 1);
    }

    field->update_definename(filedesc->get_path_name(), package_name, defined_name, is_import);
}

void FlowbufParser::check_field(const std::shared_ptr<FileDesc> file)
{
    auto message_size = file->message_count();
    for (uint32_t i = 0; i < message_size; i++) {
        std::shared_ptr<MessageDesc> message = file->lookup_message(i);
        std::string message_pathname = splice_fullname(file->get_package(), message->get_fullname());
        auto field_count = message->field_count();
        std::map<std::string, std::string> lowercase_to_field;
        for (uint32_t j = 0; j < field_count; j++) {
            std::shared_ptr<FieldDesc> field = message->lookup_field(j);
            if (field->is_repeated() && field->get_array_size() != 0) {
                add_error(field->get_name_position().m_line,
                          field->get_name_position().m_column,
                          "Field labels repeated are not allowed on array fields.");
            }

            if (field->get_array_size() != 0 && !is_array_type(field->get_type())) {
                add_error(field->get_name_position().m_line,
                          field->get_name_position().m_column,
                          "Field labels array are allowed on bool, int, uint, float or double.");
            }

            if (field->get_type() == IDL_TYPE_RAWDATA) {
                message->set_raw();
            } else if (field->get_type() == IDL_TYPE_MAP) {
                check_field_map_type(message->get_fullname(), file, field);
            } else if (field->get_type() == IDL_TYPE_CUSTOM) {
                check_field_custom_type(message->get_fullname(), file, field);
            }

            std::string lowercase_field = field->get_name();
            (void)transform(lowercase_field.begin(), lowercase_field.end(), lowercase_field.begin(), ::tolower);
            std::string field_fullname = message_pathname + "." + field->get_name();
            std::shared_ptr<Symbol> symbol = std::make_shared<Symbol>(field_fullname,
                                                      Symbol::SymbolType::TYPE_FIELD);
            auto iter = lowercase_to_field.insert(std::make_pair(lowercase_field, field->get_name()));
            symbol->set_fileDesc(file);
            if (!add_symbol(field_fullname, symbol)) {
                check_second_errors(field, file, field_fullname, message->get_name());
            } else if (!iter.second) {
                add_error(field->get_name_position().m_line, field->get_name_position().m_column,
                          "\"" + field->get_name() + "\" conflict with \"" + iter.first->second + "\".");
            }
        }
    }
    return;
}

void FlowbufParser::check_service(const std::shared_ptr<FileDesc> file)
{
    auto service_count = file->service_count();
    for (uint32_t i = 0; i < service_count; i++) {
        std::shared_ptr<ServiceDesc> service = file->lookup_service(i);
        std::string fullname = splice_fullname(file->get_package(), service->get_name());
        std::shared_ptr<Symbol> symbol = std::make_shared<Symbol>(fullname,
                                         Symbol::SymbolType::TYPE_SERVICE);
        symbol->set_fileDesc(file);
        if (!add_symbol(fullname, symbol)) {
            check_top_errors(service, file, fullname);
        }
    }
    return;
}
std::shared_ptr<Symbol> FlowbufParser::lookup_symbol_in_method(const std::shared_ptr<FileDesc> file,
                                                               const std::string &message_name)
{
    std::shared_ptr<Symbol> symbol;
    if (message_name[0] == '.') {
        std::string fullname = message_name.substr(1);
        symbol = find_symbol(fullname);
    } else {
        std::string fullname = message_name;
        // defined in this IDL file
        symbol = find_symbol(fullname);
        if (symbol == nullptr) {
            fullname = splice_fullname(file->get_package(), message_name);
            symbol = find_symbol(fullname);
        }

        std::string package = file->get_package();
        size_t index = package.find(".", 0);
        // defined in import IDL files
        while (symbol == nullptr && index != std::string::npos) {
            fullname = package.substr(0, index) + '.' + message_name;
            symbol = find_symbol(fullname);
            index++;
            index = package.find(".", index);
        }
    }
    return symbol;
}

void FlowbufParser::check_method_custom_type(const std::shared_ptr<FileDesc> file,
                                             const std::shared_ptr<MethodDesc> method,
                                             const std::string &message_name,
                                             const Position &position,
                                             MethodDesc::FieldType type)
{
    std::shared_ptr<Symbol> symbol = lookup_symbol_in_method(file, message_name);
    if (symbol == nullptr) {
        add_error(position.m_line, position.m_column,
                  "\"" + message_name + "\" is not defined.");
        return;
    } else {
        std::shared_ptr<FileDesc> filedesc = symbol->file();
        if (filedesc != nullptr && filedesc->get_path_name().compare(file->get_path_name()) != 0) {
            auto it = file->get_import_map().find(filedesc->get_path_name());
            if (it == file->get_import_map().end()) {
                add_error(position.m_line, position.m_column, "\"" + message_name + "\" is not defined.");
                return;
            }
        }

        if (!symbol->is_type(Symbol::SymbolType::TYPE_MESSAGE)) {
            add_error(position.m_line, position.m_column, "Expected message type.");
            return;
        }
    }

    std::shared_ptr<FileDesc> filedesc = symbol->file();
    bool is_import = false;
    if (filedesc != nullptr) {
        if (filedesc->get_path_name().compare(file->get_path_name()) != 0) {
            is_import = true;
            file->set_import_used(filedesc->get_path_name());
        }
        std::string package_name = filedesc->get_package();
        std::string defined_name = symbol->get_fullname().substr(package_name.empty() ? 0 : package_name.size() + 1);
        std::shared_ptr<MessageDesc> msg_desc = filedesc->lookup_message(false, "", defined_name);

        method->update_name(type, package_name, defined_name, is_import, filedesc->get_name());
        if (msg_desc != nullptr) {
            method->update_has_raw(type, msg_desc->has_raw());
        }
    }
    return;
}

void FlowbufParser::check_method(const std::shared_ptr<FileDesc> file)
{
    auto service_count = file->service_count();
    for (uint32_t i = 0; i < service_count; i++) {
        std::shared_ptr<ServiceDesc> service = file->lookup_service(i);
        auto method_count = service->method_count();
        for (uint32_t j = 0; j < method_count; j++) {
            std::shared_ptr<MethodDesc> method = service->lookup_method(j);
            std::string fullname = splice_fullname(file->get_package(), service->get_name()) +
                                                   "." + method->get_name();
            std::shared_ptr<Symbol> symbol = std::make_shared<Symbol>(fullname,
                                                Symbol::SymbolType::TYPE_METHOD);
            symbol->set_fileDesc(file);
            if (!add_symbol(fullname, symbol)) {
                check_second_errors(method, file, fullname, service->get_name());
            }

            check_method_custom_type(file, method, method->get_field_name(MethodDesc::TYPE_REQUEST),
                                     method->get_position(MethodDesc::TYPE_REQUEST), MethodDesc::TYPE_REQUEST);

            check_method_custom_type(file, method, method->get_field_name(MethodDesc::TYPE_REPLY),
                                     method->get_position(MethodDesc::TYPE_REPLY), MethodDesc::TYPE_REPLY);
        }
    }
    return;
}

void FlowbufParser::check_enum(const std::shared_ptr<FileDesc> file)
{
    for (uint32_t i = 0; i < file->enum_count(); i++) {
        std::shared_ptr<EnumDesc> enums = file->lookup_enum(i);
        std::string pathname = splice_fullname(file->get_package(), enums->get_fullname());
        std::shared_ptr<Symbol> symbol = std::make_shared<Symbol>(pathname,
                                         Symbol::SymbolType::TYPE_ENUM);
        symbol->set_fileDesc(file);
        if (!add_symbol(pathname, symbol)) {
            check_top_errors(enums, file, pathname);
        }
    }
    return;
}

void FlowbufParser::check_enum_field(const std::shared_ptr<FileDesc> file)
{
    std::set<std::string> enum_names;
    auto enum_size = file->enum_count();
    for (uint32_t i = 0; i < enum_size; i++) {
        std::shared_ptr<EnumDesc> enums = file->lookup_enum(i);
        auto field_count = enums->field_count();
        for (uint32_t j = 0; j < field_count; j++) {
            std::shared_ptr<EnumFieldDesc> field = enums->lookup_field(j);
            std::string enum_fullname = enums->get_fullname();
            std::string::size_type position = enum_fullname.find_last_of(".");
            std::string enum_field_fullname = splice_fullname(file->get_package(),
                enum_fullname.substr(0, position != std::string::npos ? position : 0)) + "." + field->get_name();
            if (enum_names.find(enum_field_fullname) != enum_names.end()) {
                add_error(field->get_name_position().m_line,
                          field->get_name_position().m_column,
                          "According to the rules of C++, "
                          "an enumeration value is a macro definition and not its field type."
                          "Therefore,\"" + field->get_name() + "\" must be unique within \"" +
                          enums->get_name() + "\".");
            }
            (void)enum_names.insert(enum_field_fullname);
            std::string fullname = splice_fullname(file->get_package(), enums->get_fullname()) +
                                                    "." + field->get_name();
            std::shared_ptr<Symbol> symbol = std::make_shared<Symbol>(fullname,
                                        Symbol::SymbolType::TYPE_ENUM_FIELD);
            symbol->set_fileDesc(file);
            if (!add_symbol(fullname, symbol)) {
                check_second_errors(field, file, fullname, enums->get_name());
            }
        }
    }
    return;
}

void FlowbufParser::check_oneof(const std::shared_ptr<FileDesc> file)
{
    for (uint32_t i = 0; i < file->oneof_count(); i++) {
        std::shared_ptr<OneofDesc> oneof = file->lookup_oneof(i);
        std::string fullname = splice_fullname(file->get_package(), oneof->get_fullname());
        std::shared_ptr<Symbol> symbol = std::make_shared<Symbol>(fullname,
                                         Symbol::SymbolType::TYPE_ONEOF);
        symbol->set_fileDesc(file);
        if (!add_symbol(fullname, symbol)) {
            check_top_errors(oneof, file, fullname);
        }
    }
    return;
}

void FlowbufParser::check_oneof_field(const std::shared_ptr<FileDesc> file)
{
    auto oneof_size = file->oneof_count();
    for (uint32_t i = 0; i < oneof_size; i++) {
        std::shared_ptr<OneofDesc> oneof = file->lookup_oneof(i);
        std::string oneof_fullname = splice_fullname(file->get_package(), oneof->get_fullname());
        auto field_count = oneof->field_count();
        std::map<std::string, std::string> lowercase_to_field;
        for (uint32_t j = 0; j < field_count; j++) {
            std::shared_ptr<FieldDesc> field = oneof->lookup_field(j);
            if (field->get_array_size() != 0 && !is_array_type(field->get_type())) {
                add_error(field->get_name_position().m_line,
                          field->get_name_position().m_column,
                          "Field labels array are allowed on bool, int, uint, float or double.");
            }

            if (field->get_type() == IDL_TYPE_RAWDATA) {
                oneof->set_raw();
            } else if (field->get_type() == IDL_TYPE_MAP) {
                add_error(field->get_name_position().m_line,
                          field->get_name_position().m_column,
                          "Field labels map are not supported in oneof.");
            }
            if (field->get_type() == IDL_TYPE_CUSTOM) {
                check_field_custom_type(oneof->get_fullname(), file, field);
            }
            if (field->get_type() == IDL_TYPE_UNION) {
                    add_error(field->get_name_position().m_line,
                              field->get_name_position().m_column,
                              "Field labels oneof are allowed in oneof.");
            }

            std::string lowercase_field = field->get_name();
            (void)transform(lowercase_field.begin(), lowercase_field.end(), lowercase_field.begin(), ::tolower);
            std::string fullname = oneof_fullname + "." + field->get_name();
            std::shared_ptr<Symbol> symbol = std::make_shared<Symbol>(fullname,
                                                      Symbol::SymbolType::TYPE_FIELD);
            auto iter = lowercase_to_field.insert(std::make_pair(lowercase_field, field->get_name()));
            symbol->set_fileDesc(file);
            if (!add_symbol(fullname, symbol)) {
                check_second_errors(field, file, fullname, oneof->get_name());
            } else if (!iter.second) {
                add_error(field->get_name_position().m_line,
                          field->get_name_position().m_column,
                          "\"" + field->get_name() + "\" conflict with \"" +
                          iter.first->second + "\".");
            }
        }
    }
    return;
}

void FlowbufParser::check_import(const std::shared_ptr<FileDesc> file)
{
    for (std::map<std::string, ImportInfo>::const_iterator iter = file->get_import_map().begin();
            iter != file->get_import_map().end(); ++iter) {
        if (!iter->second.m_is_public && !iter->second.m_used && !iter->second.m_is_weak) {
            add_warning(iter->second.m_import_position.m_line,
                        iter->second.m_import_position.m_column,
                        "warning: Import \"" + iter->second.m_enter_name + "\" is unused.");
        }
    }
}


template <class T>
bool FlowbufParser::check_has_rawdata(const std::shared_ptr<FileDesc> filedesc,
                                      const std::shared_ptr<T> t, std::set<std::string>& s)
{
    if (t == nullptr) {
        return false;
    }
    if (!s.insert(filedesc->get_package() + t->get_fullname()).second) {
        return t->has_raw();
    }

    for (uint32_t i = 0; i < static_cast<uint32_t>(t->field_count()); ++i) {
        auto field_desc = t->lookup_field(i);
        auto type = field_desc->get_type();

        std::shared_ptr<FileDesc> fd = filedesc;
        if (field_desc->is_import()) {
            fd = filedesc->lookup_import_filedesc(field_desc->get_defined_filename());
        }

        if (type == IDL_TYPE_MESSAGE) {
            std::shared_ptr<MessageDesc> msg_desc = fd->lookup_message(false,
                field_desc->get_defined_filename(), field_desc->get_definedname());
            if (check_has_rawdata(fd, msg_desc, s)) {
                t->set_raw();
            }
        } else if (type == IDL_TYPE_UNION) {
            std::shared_ptr<OneofDesc> oneof_desc = fd->lookup_oneof(false,
                field_desc->get_defined_filename(), field_desc->get_definedname());
            if (check_has_rawdata(fd, oneof_desc, s)) {
                t->set_raw();
            }
        }
    }

    return t->has_raw();
}

void FlowbufParser::check_raw(const std::shared_ptr<FileDesc> file)
{
    std::set<std::string> s;
    auto message_size = file->message_count();
    for (uint32_t i = 0; i < message_size; i++) {
        std::shared_ptr<MessageDesc> message = file->lookup_message(i);
        s.clear();
        if (check_has_rawdata(file, message, s)) {
            message->set_raw();
        }
    }
    return;
}


void FlowbufParser::check_filedesc(const std::shared_ptr<FileDesc> file)
{
    check_message(file);
    check_enum(file);
    check_oneof(file);
    check_service(file);
    check_enum_field(file);
    check_field(file);
    check_oneof_field(file);
    check_raw(file);
    check_method(file);
    check_import(file);
}

bool FlowbufParser::has_error() const
{
    return m_has_error || m_tokenizer.has_error();
}

void splice_str(std::string &str, const std::vector<std::string> list)
{
    for (uint64_t i = 0; i < list.size(); i++) {
        str += list[i];
        if (list.back() == list[i] && i != list.size() - 1) {
            str = list[i];
        }
        if (i != list.size() - 1) {
            str += " -> ";
        }
    }
}

bool FlowbufParser::parser_import_files(FileDesc &file)
{
    auto import_name_map = file.get_import_map();
    std::shared_ptr<FileDesc> filedesc = nullptr;
    for (map<std::string, ImportInfo>::const_iterator it = import_name_map.cbegin();
         it != import_name_map.cend(); ++it) {
        std::string import_path_name = it->first;
        if (m_file_table.find(import_path_name) == m_file_table.end()) {
            std::string idl_file = it->second.m_enter_name;
            filedesc = parse_single_file(idl_file);
            if (filedesc == nullptr) {
                return false;
            }
        } else if (!m_file_table.find(import_path_name)->second->is_complete()) {
            std::string str;
            splice_str(str, parser_linked);
            Position position = file.get_import_position(import_path_name);
            add_error(position.m_line,
                      position.m_column,
                      "File recursively imports itself:" + str);
            return false;
        }
        if (m_file_table.find(import_path_name) != m_file_table.end()) {
            filedesc = m_file_table.find(import_path_name)->second;
            file.update_import_map(import_path_name, filedesc);
            file.batch_add_import_map(it->second.m_is_public, filedesc->get_import_map());
        }
    }
    return true;
}

bool FlowbufParser::parse_proto_extend()
{
    RETURN_IF_FALSE(expect_and_next("extend"));
    IdentifierInfo name_details;
    RETURN_IF_FALSE(parse_definedtype(name_details, "Expected extend message name."));
    RETURN_IF_FALSE(expect_and_next("{"));
    int count = 1;
    while (count != 0 || (m_tokenizer.current().m_token == TOKENIZER_TYPE_END)) {
        if (m_tokenizer.current().m_token == TOKENIZER_TYPE_END) {
            add_error(m_tokenizer.current().m_text_line,
                      m_tokenizer.current().m_text_column,
                      "Reached end of input in extend definition (missing '}').");
            return false;
        }

        if (match_text("{")) {
            count++;
        } else if (match_text("}")) {
            count--;
        }

        if (count == 0) {
            break;
        }

        (void)m_tokenizer.next();
    }
    (void)m_tokenizer.next();
    return true;
}

std::shared_ptr<FileDesc> FlowbufParser::parse_single_file(std::string &idl_file)
{
    std::string path_name = get_pathname(idl_file);
    if (path_name.empty()) {
        std::cout<<"open file absolute path failed:" << idl_file.c_str() <<std::endl;
        return nullptr;
    }

    std::map<std::string, std::shared_ptr<FileDesc>>::const_iterator it = m_file_table.find(path_name);
    if (it != m_file_table.end()) {
        return it->second;
    }

    std::string name = get_filename(path_name);
    if (name.empty()) {
        std::cout<<"get_filename failed: " << idl_file.c_str() <<std::endl;
        return nullptr;
    }

    std::string outbuf;
    if (!read_file(path_name.c_str(), outbuf)) {
        std::cout<<"open file failed:" << idl_file.c_str() <<std::endl;
        return nullptr;
    }

    std::shared_ptr<FileDesc> file = std::make_shared<FileDesc>(name, idl_file);
    file->set_path_name(path_name);
    m_file_table[path_name] = file;
    parser_linked.push_back(file->get_name());

    if (!parse_file(idl_file, outbuf, *file)) {
        parser_linked.pop_back();
        return nullptr;
    };

    if (file->has_import()) {
        if (!parser_import_files(*file)) {
            parser_linked.pop_back();
            return nullptr;
        }
    }

    m_idlname = idl_file;
    check_filedesc(file);
    parser_linked.pop_back();
    file->parse_complete();
    return file;
}

bool FlowbufParser::parse_file(const std::string &filename, const std::string &outbuf, FileDesc &file)
{
    init_state(filename, outbuf);

    RETURN_IF_FALSE(skip_bomhead());
    RETURN_IF_FALSE(parse_syntax(file));

    bool result = true;
    while (m_tokenizer.current().m_token != TOKENIZER_TYPE_END) {
        while (match_text(";")) {
            (void)m_tokenizer.next();
        }

        file.set_comment_sub(parse_comment());
        if (match_text("message")) {
            result = parse_message(file, nullptr);
        } else if (match_text("enum")) {
            result = parse_enum(file, nullptr);
        } else if (match_text("service")) {
            result = parse_service(file);
        } else if (match_text("package")) {
            result = parse_package(file);
        } else if (match_text("import")) {
            result = parse_import(file);
        } else if (match_text("oneof")) {
            result = parse_oneof(file, nullptr);
        } else if (is_proto() && match_text("extend")) {
            result = parse_proto_extend();
        } else if (match_text("option")) {
            result = parse_option();
        } else {
            result = false;
            add_error(m_tokenizer.current().m_text_line,
                      m_tokenizer.current().m_text_column,
                      "Expected top-level statement (e.g. \"message\").");
        }

        if (!result) {
            skip_error_block(true);
            result = true;
        }
    }
    return !m_has_error;
}

bool FlowbufParser::parse_idlfiles(vector<string> idl_files, vector<shared_ptr<FileDesc>> &filedescs)
{
    for (auto &idl_file : idl_files) {
        shared_ptr<FileDesc> filedesc = parse_single_file(idl_file);
        if (filedesc == nullptr) {
            return false;
        }
        filedescs.push_back(filedesc);
    }
    return true;
}

void FlowbufParser::set_cmd_option(bool is_proto)
{
    m_is_proto = is_proto;
}

}