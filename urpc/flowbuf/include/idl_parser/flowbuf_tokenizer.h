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

#ifndef FLOWBUF_TOKENIZER_H
#define FLOWBUF_TOKENIZER_H

#include <string>

namespace flowbuf {
bool ReadFileContent(const std::string &filename, std::string &outbuf);
std::string GetFilename(const std::string &idl_file);

enum TokenizerType {
    TOKENIZER_TYPE_INIT = 0,
    TOKENIZER_TYPE_END,
    TOKENIZER_TYPE_IDENTIFIER,
    TOKENIZER_TYPE_INTEGER,
    TOKENIZER_TYPE_FLOAT,
    TOKENIZER_TYPE_STRING,
    TOKENIZER_TYPE_COMMENT,
    TOKENIZER_TYPE_SYMBOL,
};

struct Token {
    TokenizerType m_token;
    std::string m_text;
    int m_text_line;
    int m_text_column;
};

class FlowbufTokenizer {
public:
    FlowbufTokenizer();
    ~FlowbufTokenizer();

    bool process_bomhead(void);
    void set_cmd_option(bool is_proto);
    void parse_string(const std::string& text, std::string &output) const;
    bool parse_integer(uint64_t &val);
    bool next();
    const std::string &get_error() const;
    bool has_error() const;

    const Token& current() const;
    char current_char() const;
    void init_input(const std::string &text, const std::string &filename);
    inline bool match_token(TokenizerType token) const;

private:

    bool process_comment(void);
    void process_string(void);
    void process_identifier();
    void process_string_escape();
    bool process_number(void);
    void process_symbol(char c);

    void next_char();
    void add_error(const std::string &error);

    bool is_proto() const;

    inline bool is_escape(char c) const;
    inline bool is_digit(char c) const;
    inline bool is_letter(char c) const;
    inline bool is_alpha(char c) const;
    inline bool is_hexdigit(char c) const;
    inline bool is_octaldigit(char c) const;

    inline bool match_char(char c) const;
    inline bool match_text(const std::string &text) const;

    Token m_current;
    int m_line;
    int m_column;

    std::string m_filename;
    std::string m_errors;

    const char *m_current_char;
    bool m_has_error;
    bool m_is_proto;

    bool parse_scientific_notation(bool &is_float, bool is_not_decimal_base);
    bool parse_base_number(bool &is_float, bool &is_not_decimal_base);
};

inline bool FlowbufTokenizer::match_token(TokenizerType token) const
{
    return (m_current.m_token == token);
}

}
#endif  // FLOWBUF_TOKENIZER_H