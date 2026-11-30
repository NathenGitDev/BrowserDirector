#pragma once
#include <string>
#include <string_view>
#include <vector>
namespace browserdirector::css {
enum class TokenType { Ident, Hash, String, Number, Dimension, Percentage, Colon, Semicolon, Comma, OpenBrace, CloseBrace, OpenParen, CloseParen, OpenBracket, CloseBracket, Delim, Whitespace, End };
struct Token { TokenType type{TokenType::End}; std::string value; double number{0}; };
class Tokenizer { public: explicit Tokenizer(std::string_view input); [[nodiscard]] std::vector<Token> tokenize() const; private: std::string input_; };
}