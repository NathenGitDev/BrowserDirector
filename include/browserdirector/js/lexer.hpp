#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace browserdirector::js {

enum class TokenKind {
    End,
    Identifier,
    Keyword,
    Number,
    String,
    Punctuator,
    Invalid
};

struct SourcePosition {
    std::size_t offset{0};
    std::size_t line{1};
    std::size_t column{1};
};

struct Token {
    TokenKind kind{TokenKind::End};
    std::string lexeme;
    std::string decoded;
    SourcePosition start;
};

struct LexError {
    SourcePosition position;
    std::string message;
};

struct LexerOptions {
    std::size_t maximum_tokens{1'000'000};
    std::size_t maximum_token_bytes{1024U * 1024U};
};

struct LexResult {
    std::vector<Token> tokens;
    std::vector<LexError> errors;
};

class Lexer final {
public:
    explicit Lexer(std::string_view source, LexerOptions options = {});
    [[nodiscard]] LexResult tokenize();

private:
    [[nodiscard]] char peek(std::size_t lookahead = 0) const;
    char advance();
    bool match(char expected);
    void skip_trivia();
    [[nodiscard]] Token scan_token();
    [[nodiscard]] Token scan_identifier();
    [[nodiscard]] Token scan_number();
    [[nodiscard]] Token scan_string(char quote);
    [[nodiscard]] bool at_end() const;
    [[nodiscard]] SourcePosition position() const;
    void report(SourcePosition where, std::string message);

    std::string_view source_;
    LexerOptions options_;
    std::size_t offset_{0};
    std::size_t line_{1};
    std::size_t column_{1};
    LexResult result_;
};

} // namespace browserdirector::js
