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
#include <map>
#include <limits>
#include <climits>
#include <cstdint>
#ifdef _WIN32
#include <windows.h>
#include "shlwapi.h"
#else
#include <sys/types.h>
#include <sys/stat.h>
#endif

#include "flowbuf_tokenizer.h"

namespace flowbuf {
const uint32_t OCTAL_BASE = 8;
const uint32_t DECIMAL_BASE = 10;
const uint32_t HEX_BASE = 16;

bool read_file(const std::string &filename, std::string &outbuf)
{
#ifdef _WIN32
        char path[MAX_PATH] = {0};
        if (filename.length() >= MAX_PATH || !PathCanonicalize(&path[0], filename.c_str())) {
            return false;
        }
#else
        if (filename.size() >= PATH_MAX) {
            return false;
        }
        auto path = realpath(filename.c_str(), nullptr);
        if (path == nullptr) {
            return false;
        }
#endif

    std::ifstream ifs;
    ifs.open(path, std::ifstream::in | std::ios::binary);
#ifndef _WIN32
    free(path);
#endif
    if (!ifs.is_open()) {
        return false;
    }

    (void)ifs.seekg(0, std::ios::end);
    auto length = ifs.tellg();
    (void)ifs.seekg(0, std::ios::beg);

    if (length < 0 || static_cast<uintmax_t>(length) > SIZE_MAX) {
        return false;
    }

    outbuf.resize(static_cast<std::size_t>(length));
    (void)ifs.read(&(outbuf)[0], static_cast<std::streamsize>(outbuf.size()));
    ifs.close();
    return true;
}

std::string get_filename(const std::string &idl_file)
{
#ifdef _WIN32
    DWORD attribute = GetFileAttributes(idl_file.c_str());
    if (attribute != INVALID_FILE_ATTRIBUTES && (attribute & FILE_ATTRIBUTE_DIRECTORY)) {
        return "";
    }
#else
    struct stat s;
    if (stat(idl_file.c_str(), &s) == 0 && S_ISDIR(s.st_mode)) {
        return "";
    }
#endif

    size_t end = idl_file.find_last_of('.');
    if (end == std::string::npos) {
        return "";
    }

#ifdef _WIN32
    size_t start = idl_file.find_last_of('\\');
#else
    size_t start = idl_file.find_last_of('/');
#endif
    if (start == std::string::npos) {
        return idl_file.substr(0, end);
    } else {
        return idl_file.substr(start + 1, (end - start) - 1);
    }
}

uint32_t char_to_int(char c)
{
    if (c >= '0' && c <= '9') {
        return static_cast<uint32_t>(c - '0');
    } else if (c >= 'a' && c <= 'f') {
        return static_cast<uint32_t>(c - 'a') + DECIMAL_BASE;
    } else if (c >= 'A' && c <= 'F') {
        return static_cast<uint32_t>(c - 'A') + DECIMAL_BASE;
    }
    return 0;
}

FlowbufTokenizer::FlowbufTokenizer()
    : m_current(),
      m_line(1),
      m_column(1),
      m_current_char(nullptr),
      m_has_error(false),
      m_is_proto(false) {}

FlowbufTokenizer::~FlowbufTokenizer()
{
    m_current_char = nullptr;
}

inline bool FlowbufTokenizer::is_escape(char c) const
{
    return (c == 'a' || c == 'b' || c == 'f' || c == 'n' ||
            c == 'r' || c == 't' || c == 'v' || c == '\\' ||
            c == '?' || c == '\'' || c == '\"');
}

inline bool FlowbufTokenizer::is_digit(char c) const
{
    return (c >= '0' && c <= '9');
}

inline bool FlowbufTokenizer::is_letter(char c) const
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c == '_');
}

inline bool FlowbufTokenizer::is_alpha(char c) const
{
    return is_letter(c) || is_digit(c);
}

inline bool FlowbufTokenizer::is_hexdigit(char c) const
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
           (c >= 'A' && c <= 'F');
}

inline bool FlowbufTokenizer::is_octaldigit(char c) const
{
    return (c >= '0' && c <= '7');
}

inline bool FlowbufTokenizer::match_char(char c) const
{
    return (*m_current_char == c);
}

inline bool FlowbufTokenizer::match_text(const std::string &text) const
{
    return (text.compare(m_current.m_text) == 0);
}

void FlowbufTokenizer::set_cmd_option(bool is_proto)
{
    m_is_proto = is_proto;
}

bool FlowbufTokenizer::is_proto() const
{
    return m_is_proto;
}

bool FlowbufTokenizer::parse_integer(uint64_t &val)
{
    uint32_t base = DECIMAL_BASE;
    uint32_t index = 0;
    auto size = m_current.m_text.size();
    uint64_t value = 0;

    if (m_current.m_text[index] == '0') {
        index++;
        if (m_current.m_text[index] == 'x' || m_current.m_text[index] == 'X') {
            base = HEX_BASE;
            index++;
        } else {
            base = OCTAL_BASE;
        }
    }
    uint64_t max = UINT64_MAX / base;
    for (; index < size; index++) {
        if (value > max) {
            return false;
        }
        uint64_t pre_next_value = value * base;
        if ((UINT64_MAX - pre_next_value) < static_cast<uint64_t>(char_to_int(m_current.m_text[index]))) {
            return false;
        }
        value = pre_next_value + static_cast<uint64_t>(char_to_int(m_current.m_text[index]));
    }

    val = value;
    return true;
}

bool FlowbufTokenizer::next()
{
    m_current.m_token = TOKENIZER_TYPE_INIT;
    m_current.m_text.clear();
    while (true) {
        char c = *m_current_char;
        if (c == '\0') {
            m_current.m_token = TOKENIZER_TYPE_END;
            m_current.m_text.clear();
            return true;
        } else if (c == ' ' || c == '\r' || c == '\t' || c == '\n') {
            next_char();
        } else if (c == '/') {
            if (process_comment()) {
                return true;
            }
        } else if (c == '\"' || c == '\'') {
            process_string();
            return true;
        } else if (c == '.') {
            if (is_digit(m_current_char[1])) {
                return process_number();
            } else {
                process_symbol(c);
                return true;
            }
        } else if (is_letter(c)) {
            process_identifier();
            return true;
        } else if (is_digit(c)) {
            return process_number();
        } else {
            if ((static_cast<std::uint8_t>(c) & 0x80) != 0) {
                add_error("Interpreting non ascii codepoint.");
            }

            process_symbol(c);
            return true;
        }
    }
}

void FlowbufTokenizer::next_char()
{
    if (match_char('\n')) {
        m_line++;
        m_column = 1;
    } else {
        m_column++;
    }

    m_current_char++;
}

bool FlowbufTokenizer::process_bomhead(void)
{
    if (!match_char(static_cast<char>(0xEF))) {
        return true;
    }

    next_char();
    if (!match_char(static_cast<char>(0xBB))) {
        add_error("Invalid utf-8 byte order mark.");
        return false;
    }

    next_char();
    if (!match_char(static_cast<char>(0xBF))) {
        add_error("Invalid utf-8 byte order mark.");
        return false;
    }
    next_char();

    return true;
}

bool FlowbufTokenizer::process_comment()
{
    if (m_current_char[1] != '/' && m_current_char[1] != '*') {
        process_symbol(*m_current_char);
        return true;
    }

    const char *start = m_current_char;
    m_current.m_text_line = m_line;
    m_current.m_text_column = m_column;

    next_char();
    if (match_char('/')) {
        do {
            next_char();
        } while (!match_char('\0') && !match_char('\r') && !match_char('\n'));
    } else {
        do {
            next_char();
            if (match_char('/') && m_current_char[1] == '*') {
                add_error("\"/*\" inside block comment.  Block comments cannot be nested.");
            }
            if (match_char('\0')) {
                add_error("End-of-file inside block comment.");
                m_current.m_token = TOKENIZER_TYPE_COMMENT;
                (void)m_current.m_text.append(start, m_current_char);
                return false;
            }
            if (match_char('*') && m_current_char[1] == '/') {
                next_char();
                next_char();
                break;
            }
        } while (true);
    }

    if (is_proto()) {
        m_current.m_token = TOKENIZER_TYPE_COMMENT;
        (void)m_current.m_text.append(start, m_current_char);
        return true;
    } else {
        m_current.m_token = TOKENIZER_TYPE_INIT;
        m_current.m_text.clear();
        return false;
    }
}

void FlowbufTokenizer::process_identifier()
{
    const char *start = m_current_char;
    m_current.m_text_line = m_line;
    m_current.m_text_column = m_column;
    while (is_alpha(*m_current_char)) {
        next_char();
    }

    m_current.m_token = TOKENIZER_TYPE_IDENTIFIER;
    (void)m_current.m_text.append(start, m_current_char);

    return;
}

void FlowbufTokenizer::process_string_escape()
{
    next_char();
    if (is_escape(current_char()) || is_octaldigit(current_char())) {
        next_char();
    } else if (match_char('x') || match_char('X')) {
        next_char();
        if (!is_hexdigit(current_char())) {
            add_error("Invalid hex digits for escape sequence.");
        }
    } else {
        add_error("Invalid escape code.");
    }

    return;
}

void FlowbufTokenizer::process_string()
{
    bool normal = true;
    const char *start = m_current_char;
    next_char();

    m_current.m_text_line = m_line;
    m_current.m_text_column = m_column;
    while (*start != current_char()) {
        if (match_char('\0')) {
            add_error("Error end of string.");
            normal = false;
            break;
        } else if (match_char('\n')) {
            add_error("Multiline strings are not supported.");
            normal = false;
            break;
        } else if (match_char('\\')) {
            process_string_escape();
        } else {
            next_char();
        }
    }
    m_current.m_token = TOKENIZER_TYPE_STRING;
    (void)m_current.m_text.append(start + 1, m_current_char);

    if (normal) {
        next_char();
    }
}

void FlowbufTokenizer::parse_string(const std::string &text, std::string &output) const
{
    output.clear();
    output = text;
    return;
}
/*
 * Parsing base numbers
 * @param is_float
 */
bool FlowbufTokenizer::parse_base_number(bool &is_float, bool &is_not_decimal_base)
{
    int dot_count = 0;

    if (match_char('0')) {
        is_not_decimal_base = false;
        next_char();
        if (match_char('x') || match_char('X')) {
            do {
                next_char();
                dot_count++;
            } while (is_hexdigit(*m_current_char));

            if (!is_hexdigit(*m_current_char) && dot_count <= 1) {
                add_error("\"0x\" must be followed by hex digits.");
                return false;
            }
        } else if (match_char('.')) {
            dot_count++;
            is_float = true;
            do {
                next_char();
            } while (is_digit(*m_current_char));
        } else if (match_char('e') || match_char('E')) {
            is_not_decimal_base = true;
            return true;
        } else {
            while (is_octaldigit(*m_current_char)) {
                next_char();
            }
        }
    } else if ((match_char('.'))) {
        dot_count++;
        is_float = true;
        do {
            next_char();
        } while (is_digit(*m_current_char));
    } else {
        do {
            next_char();
            if (match_char('.')) {
                dot_count++;
                is_float = true;
                next_char();
            }
        } while (is_digit(*m_current_char) && dot_count <= 1);
    }
    return true;
}

/*
 * Parsing scientific notation
 * @param is_float
 */
bool FlowbufTokenizer::parse_scientific_notation(bool &is_float, bool is_not_decimal_base)
{
    if (match_char('e') || match_char('E')) {
        if (!is_not_decimal_base) {
            add_error("expect non-hex or octal.");
            return false;
        }
        is_float = true;
        next_char();
        if (match_char('-') || match_char('+')) {
            next_char();
        }
        if (!is_digit(*m_current_char)) {
            add_error("\"e\" must be followed by exponent.");
        }
        while (is_digit(*m_current_char)) {
            next_char();
        }
    }
    return true;
}

bool FlowbufTokenizer::process_number(void)
{
    bool is_float = false;
    bool is_not_decimal_base = true;
    const char *start = m_current_char;

    m_current.m_text_line = m_line;
    m_current.m_text_column = m_column;

    if (!parse_base_number(is_float, is_not_decimal_base)) {
        return false;
    }
    if (!parse_scientific_notation(is_float, is_not_decimal_base)) {
        return false;
    }

    m_current.m_token = is_float ? TOKENIZER_TYPE_FLOAT : TOKENIZER_TYPE_INTEGER;
    (void)m_current.m_text.append(start, m_current_char);

    if (is_letter(*m_current_char) || match_char('.')) {
        add_error("invalid number.");
        return false;
    }

    return true;
}

void FlowbufTokenizer::process_symbol(char c)
{
    m_current.m_text_line = m_line;
    m_current.m_text_column = m_column;
    m_current.m_token = TOKENIZER_TYPE_SYMBOL;
    m_current.m_text.push_back(c);
    next_char();

    return;
}

char FlowbufTokenizer::current_char() const
{
    return *m_current_char;
}

const Token &FlowbufTokenizer::current() const
{
    return m_current;
}

bool FlowbufTokenizer::has_error() const
{
    return m_has_error;
}

const std::string &FlowbufTokenizer::get_error() const
{
    return m_errors;
}

void FlowbufTokenizer::add_error(const std::string &error)
{
    m_has_error = true;
    std::string msg = m_filename + ":" + std::to_string(m_line) + ":" +
          std::to_string(m_column) + ": " + error;
    std::cout<<msg<<std::endl;

    if (!m_errors.empty()) {
        m_errors += "\n";
    }
    m_errors += msg;
    return;
}

void FlowbufTokenizer::init_input(const std::string &text, const std::string &filename)
{
    m_current_char = text.c_str();
    m_line = 1;
    m_column = 1;
    m_filename = filename;
    m_errors.clear();
}
}