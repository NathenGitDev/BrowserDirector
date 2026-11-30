#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace browserdirector::html {

enum class TokenType { Text, StartTag, EndTag, Comment, Doctype, EndOfFile };

struct Attribute { std::string name; std::string value; };
struct Token {
    TokenType type{TokenType::EndOfFile};
    std::string name;
    std::string data;
    std::vector<Attribute> attributes;
    bool self_closing{false};
    [[nodiscard]] std::string attribute(std::string_view key) const;
};

class Tokenizer {
public:
    explicit Tokenizer(std::string_view input);
    [[nodiscard]] Token next();
private:
    std::string_view input_;
    std::size_t position_{0};
    [[nodiscard]] Token text();
    [[nodiscard]] Token markup();
};

} // namespace browserdirector::html
