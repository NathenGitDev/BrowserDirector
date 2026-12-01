#include "browserdirector/html/tokenizer.hpp"
#include "browserdirector/html/entities.hpp"

#include <algorithm>
#include <cctype>

namespace browserdirector::html {
namespace {
std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}
void skip_space(std::string_view s, std::size_t& p) {
    while (p < s.size() && std::isspace(static_cast<unsigned char>(s[p]))) ++p;
}
std::string read_name(std::string_view s, std::size_t& p) {
    const auto begin = p;
    while (p < s.size() && (std::isalnum(static_cast<unsigned char>(s[p])) ||
           s[p] == '-' || s[p] == '_' || s[p] == ':')) ++p;
    return lower(std::string(s.substr(begin, p - begin)));
}
bool ascii_equal_ci(std::string_view left, std::string_view right) {
    if (left.size() != right.size()) return false;
    for (std::size_t i = 0; i < left.size(); ++i) {
        const auto a = static_cast<unsigned char>(left[i]);
        const auto b = static_cast<unsigned char>(right[i]);
        if (std::tolower(a) != std::tolower(b)) return false;
    }
    return true;
}
}
std::string Token::attribute(std::string_view key) const {
    const auto wanted = lower(std::string(key));
    for (const auto& item : attributes) if (item.name == wanted) return item.value;
    return {};
}
Tokenizer::Tokenizer(std::string_view input) : input_(input) {}
Token Tokenizer::next() {
    if (position_ >= input_.size()) return {};
    return input_[position_] == '<' ? markup() : text();
}
std::string Tokenizer::raw_text_until_end_tag(std::string_view tag) {
    const std::string prefix = "</" + std::string(tag);
    std::size_t search = position_;
    while (search < input_.size()) {
        const auto candidate = input_.find('<', search);
        if (candidate == std::string_view::npos) break;
        const auto remaining = input_.substr(candidate);
        if (remaining.size() >= prefix.size() &&
            ascii_equal_ci(remaining.substr(0, prefix.size()), prefix)) {
            const auto after_name = candidate + prefix.size();
            if (after_name == input_.size() || input_[after_name] == '>' ||
                input_[after_name] == '/' ||
                std::isspace(static_cast<unsigned char>(input_[after_name]))) {
                const std::string content(input_.substr(position_, candidate - position_));
                position_ = candidate;
                return content;
            }
        }
        search = candidate + 1;
    }
    const std::string content(input_.substr(position_));
    position_ = input_.size();
    return content;
}
Token Tokenizer::text() {
    const auto end = input_.find('<', position_);
    const auto count = (end == std::string_view::npos ? input_.size() : end) - position_;
    Token token{TokenType::Text};
    token.data = decode_character_references(input_.substr(position_, count));
    position_ += count;
    return token;
}
Token Tokenizer::markup() {
    if (input_.substr(position_, 4) == "<!--") {
        const auto end = input_.find("-->", position_ + 4);
        Token token{TokenType::Comment};
        const auto stop = end == std::string_view::npos ? input_.size() : end;
        token.data = std::string(input_.substr(position_ + 4, stop - position_ - 4));
        position_ = end == std::string_view::npos ? input_.size() : end + 3;
        return token;
    }
    const auto end = input_.find('>', position_ + 1);
    if (end == std::string_view::npos) {
        Token token{TokenType::Text};
        token.data = decode_character_references(input_.substr(position_));
        position_ = input_.size();
        return token;
    }
    auto raw = input_.substr(position_ + 1, end - position_ - 1);
    position_ = end + 1;
    std::size_t p = 0;
    skip_space(raw, p);
    if (p < raw.size() && raw[p] == '!') {
        ++p;
        skip_space(raw, p);
        Token token{TokenType::Doctype};
        token.data = std::string(raw.substr(p));
        return token;
    }
    bool closing = p < raw.size() && raw[p] == '/';
    if (closing) ++p;
    Token token{closing ? TokenType::EndTag : TokenType::StartTag};
    token.name = read_name(raw, p);
    while (p < raw.size()) {
        skip_space(raw, p);
        if (p >= raw.size()) break;
        if (raw[p] == '/') { token.self_closing = true; ++p; continue; }
        const auto before = p;
        auto name = read_name(raw, p);
        if (name.empty()) { ++p; continue; }
        skip_space(raw, p);
        std::string value;
        if (p < raw.size() && raw[p] == '=') {
            ++p; skip_space(raw, p);
            if (p < raw.size() && (raw[p] == '"' || raw[p] == '\'')) {
                const char quote = raw[p++];
                const auto value_end = raw.find(quote, p);
                const auto stop = value_end == std::string_view::npos ? raw.size() : value_end;
                value = std::string(raw.substr(p, stop - p));
                p = value_end == std::string_view::npos ? raw.size() : value_end + 1;
            } else {
                const auto value_begin = p;
                while (p < raw.size() && !std::isspace(static_cast<unsigned char>(raw[p])) && raw[p] != '>') ++p;
                value = std::string(raw.substr(value_begin, p - value_begin));
            }
        }
        token.attributes.push_back({std::move(name), decode_character_references(value)});
        if (p == before) ++p;
    }
    return token;
}
} // namespace browserdirector::html
