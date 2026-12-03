#include "browserdirector/js/lexer.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <string_view>

namespace browserdirector::js {
namespace {

bool identifier_start(unsigned char ch) {
    return std::isalpha(ch) != 0 || ch == '_' || ch == '$' || ch >= 0x80;
}
bool identifier_part(unsigned char ch) {
    return identifier_start(ch) || std::isdigit(ch) != 0;
}
bool is_keyword(std::string_view word) {
    constexpr std::array words{
        "await", "break", "case", "catch", "class", "const", "continue",
        "debugger", "default", "delete", "do", "else", "export", "extends",
        "false", "finally", "for", "function", "if", "import", "in",
        "instanceof", "let", "new", "null", "return", "super", "switch",
        "this", "throw", "true", "try", "typeof", "var", "void", "while",
        "with", "yield"
    };
    return std::find(words.begin(), words.end(), word) != words.end();
}
int hex_value(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}
void append_utf8(std::string& out, unsigned value) {
    if (value <= 0x7f) out.push_back(static_cast<char>(value));
    else if (value <= 0x7ff) {
        out.push_back(static_cast<char>(0xc0 | (value >> 6)));
        out.push_back(static_cast<char>(0x80 | (value & 0x3f)));
    } else if (value <= 0xffff && !(value >= 0xd800 && value <= 0xdfff)) {
        out.push_back(static_cast<char>(0xe0 | (value >> 12)));
        out.push_back(static_cast<char>(0x80 | ((value >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (value & 0x3f)));
    } else if (value <= 0x10ffff) {
        out.push_back(static_cast<char>(0xf0 | (value >> 18)));
        out.push_back(static_cast<char>(0x80 | ((value >> 12) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | ((value >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (value & 0x3f)));
    } else append_utf8(out, 0xfffd);
}

} // namespace

Lexer::Lexer(std::string_view source, LexerOptions options)
    : source_(source), options_(options) {}

bool Lexer::at_end() const { return offset_ >= source_.size(); }
char Lexer::peek(std::size_t lookahead) const {
    const auto index = offset_ + lookahead;
    return index < source_.size() ? source_[index] : '\0';
}
SourcePosition Lexer::position() const { return {offset_, line_, column_}; }
char Lexer::advance() {
    if (at_end()) return '\0';
    const char ch = source_[offset_++];
    if (ch == '\n') { ++line_; column_ = 1; }
    else ++column_;
    return ch;
}
bool Lexer::match(char expected) {
    if (peek() != expected) return false;
    advance();
    return true;
}
void Lexer::report(SourcePosition where, std::string message) {
    result_.errors.push_back({where, std::move(message)});
}

void Lexer::skip_trivia() {
    for (;;) {
        while (std::isspace(static_cast<unsigned char>(peek())) != 0) advance();
        if (peek() == '/' && peek(1) == '/') {
            while (!at_end() && peek() != '\n') advance();
            continue;
        }
        if (peek() == '/' && peek(1) == '*') {
            const auto start = position();
            advance(); advance();
            while (!at_end() && !(peek() == '*' && peek(1) == '/')) advance();
            if (at_end()) report(start, "Unterminated block comment");
            else { advance(); advance(); }
            continue;
        }
        break;
    }
}

Token Lexer::scan_identifier() {
    const auto start = position();
    const auto begin = offset_;
    advance();
    while (identifier_part(static_cast<unsigned char>(peek()))) advance();
    Token token;
    token.lexeme = std::string(source_.substr(begin, offset_ - begin));
    token.decoded = token.lexeme;
    token.start = start;
    token.kind = is_keyword(token.lexeme) ? TokenKind::Keyword : TokenKind::Identifier;
    return token;
}

Token Lexer::scan_number() {
    const auto start = position();
    const auto begin = offset_;
    auto consume_digits = [this](int base) {
        bool any = false;
        while (true) {
            const char ch = peek();
            const int digit = hex_value(ch);
            if (digit >= 0 && digit < base) { advance(); any = true; }
            else if (ch == '_' && any) {
                advance();
                const int next = hex_value(peek());
                if (next < 0 || next >= base) break;
            } else break;
        }
        return any;
    };

    bool valid = true;
    if (peek() == '0' && (peek(1) == 'x' || peek(1) == 'X' ||
        peek(1) == 'b' || peek(1) == 'B' || peek(1) == 'o' || peek(1) == 'O')) {
        const char prefix = peek(1);
        advance(); advance();
        const int base = (prefix == 'x' || prefix == 'X') ? 16 :
                         (prefix == 'b' || prefix == 'B') ? 2 : 8;
        valid = consume_digits(base);
    } else {
        if (peek() == '.') advance();
        const bool before = consume_digits(10);
        if (peek() == '.' && source_[offset_ - 1] != '.') {
            advance();
            consume_digits(10);
        }
        if (!before && source_[begin] != '.') valid = false;
        if (peek() == 'e' || peek() == 'E') {
            advance();
            if (peek() == '+' || peek() == '-') advance();
            if (!consume_digits(10)) valid = false;
        }
    }
    if (identifier_start(static_cast<unsigned char>(peek()))) valid = false;
    Token token;
    token.kind = valid ? TokenKind::Number : TokenKind::Invalid;
    token.lexeme = std::string(source_.substr(begin, offset_ - begin));
    token.decoded = token.lexeme;
    token.start = start;
    if (!valid) report(start, "Malformed numeric literal");
    return token;
}

Token Lexer::scan_string(char quote) {
    const auto start = position();
    const auto begin = offset_;
    advance();
    std::string decoded;
    bool valid = true;
    while (!at_end() && peek() != quote) {
        const char ch = advance();
        if (ch == '\n' || ch == '\r') {
            valid = false;
            report(start, "Unterminated string literal");
            break;
        }
        if (ch != '\\') { decoded.push_back(ch); continue; }
        if (at_end()) { valid = false; break; }
        const char escaped = advance();
        switch (escaped) {
        case 'n': decoded.push_back('\n'); break;
        case 'r': decoded.push_back('\r'); break;
        case 't': decoded.push_back('\t'); break;
        case 'b': decoded.push_back('\b'); break;
        case 'f': decoded.push_back('\f'); break;
        case 'v': decoded.push_back('\v'); break;
        case '0': decoded.push_back('\0'); break;
        case '\\': decoded.push_back('\\'); break;
        case '/': decoded.push_back('/'); break;
        case '\'': decoded.push_back('\''); break;
        case '"': decoded.push_back('"'); break;
        case 'x':
        case 'u': {
            const int digits = escaped == 'x' ? 2 : 4;
            unsigned value = 0;
            bool escape_valid = true;
            for (int i = 0; i < digits; ++i) {
                const int digit = hex_value(peek());
                if (digit < 0) { escape_valid = false; break; }
                value = value * 16U + static_cast<unsigned>(digit);
                advance();
            }
            if (!escape_valid) {
                valid = false;
                report(start, "Invalid hexadecimal escape in string literal");
            } else append_utf8(decoded, value);
            break;
        }
        case '\n': break;
        default: decoded.push_back(escaped); break;
        }
    }
    if (peek() == quote) advance();
    else if (valid) { valid = false; report(start, "Unterminated string literal"); }
    Token token;
    token.kind = valid ? TokenKind::String : TokenKind::Invalid;
    token.lexeme = std::string(source_.substr(begin, offset_ - begin));
    token.decoded = std::move(decoded);
    token.start = start;
    return token;
}

Token Lexer::scan_token() {
    skip_trivia();
    const auto start = position();
    if (at_end()) return {TokenKind::End, {}, {}, start};
    const auto ch = static_cast<unsigned char>(peek());
    if (identifier_start(ch)) return scan_identifier();
    if (std::isdigit(ch) != 0 || (peek() == '.' && std::isdigit(
            static_cast<unsigned char>(peek(1))) != 0)) return scan_number();
    if (peek() == '\'' || peek() == '"') return scan_string(peek());

    constexpr std::array<std::string_view, 31> operators{
        ">>>=", "===", "!==", "**=", "&&=", "||=", "??=", ">>>",
        "<<=", ">>=", "=>", "==", "!=", "<=", ">=", "++", "--",
        "&&", "||", "??", "?.", "**", "+=", "-=", "*=", "/=",
        "%=", "&=", "|=", "^=", "<<"
    };
    for (const auto op : operators) {
        if (source_.substr(offset_, op.size()) == op) {
            for (std::size_t i = 0; i < op.size(); ++i) advance();
            return {TokenKind::Punctuator, std::string(op), std::string(op), start};
        }
    }
    constexpr std::string_view single = "{}()[];,.<>+-*/%&|^!~?:=";
    if (single.find(peek()) != std::string_view::npos) {
        const char value = advance();
        return {TokenKind::Punctuator, std::string(1, value), std::string(1, value), start};
    }
    const char invalid = advance();
    report(start, "Unexpected character in JavaScript source");
    return {TokenKind::Invalid, std::string(1, invalid), {}, start};
}

LexResult Lexer::tokenize() {
    result_ = {};
    while (result_.tokens.size() < options_.maximum_tokens) {
        const auto token_start = position();
        auto token = scan_token();
        if (token.lexeme.size() > options_.maximum_token_bytes) {
            report(token_start, "Token exceeds configured size limit");
            token.kind = TokenKind::Invalid;
        }
        const bool done = token.kind == TokenKind::End;
        result_.tokens.push_back(std::move(token));
        if (done) return std::move(result_);
    }
    report(position(), "Token count exceeds configured limit");
    result_.tokens.push_back({TokenKind::End, {}, {}, position()});
    return std::move(result_);
}

} // namespace browserdirector::js
