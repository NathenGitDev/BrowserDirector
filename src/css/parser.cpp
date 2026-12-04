#include "browserdirector/css/parser.hpp"

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

namespace browserdirector::css {
namespace {

bool space(char ch) {
    return std::isspace(static_cast<unsigned char>(ch)) != 0;
}

std::string trim(std::string_view value) {
    std::size_t first = 0;
    while (first < value.size() && space(value[first])) ++first;
    std::size_t last = value.size();
    while (last > first && space(value[last - 1])) --last;
    return std::string(value.substr(first, last - first));
}

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

std::size_t skip_comment(std::string_view source, std::size_t position) {
    const auto end = source.find("*/", position + 2);
    return end == std::string_view::npos ? source.size() : end + 2;
}

std::size_t find_rule_open(std::string_view source, std::size_t position) {
    char quote = 0;
    int parentheses = 0;
    int brackets = 0;
    for (std::size_t i = position; i < source.size(); ++i) {
        const char ch = source[i];
        if (quote) {
            if (ch == '\\' && i + 1 < source.size()) { ++i; continue; }
            if (ch == quote) quote = 0;
            continue;
        }
        if (ch == '/' && i + 1 < source.size() && source[i + 1] == '*') {
            i = skip_comment(source, i) - 1;
            continue;
        }
        if (ch == '"' || ch == '\'') { quote = ch; continue; }
        if (ch == '(') ++parentheses;
        else if (ch == ')' && parentheses > 0) --parentheses;
        else if (ch == '[') ++brackets;
        else if (ch == ']' && brackets > 0) --brackets;
        else if (ch == '{' && parentheses == 0 && brackets == 0) return i;
        else if (ch == '}' && parentheses == 0 && brackets == 0) return std::string_view::npos;
    }
    return std::string_view::npos;
}

std::size_t find_rule_close(std::string_view source, std::size_t open) {
    char quote = 0;
    int parentheses = 0;
    int depth = 1;
    for (std::size_t i = open + 1; i < source.size(); ++i) {
        const char ch = source[i];
        if (quote) {
            if (ch == '\\' && i + 1 < source.size()) { ++i; continue; }
            if (ch == quote) quote = 0;
            continue;
        }
        if (ch == '/' && i + 1 < source.size() && source[i + 1] == '*') {
            i = skip_comment(source, i) - 1;
            continue;
        }
        if (ch == '"' || ch == '\'') { quote = ch; continue; }
        if (ch == '(') ++parentheses;
        else if (ch == ')' && parentheses > 0) --parentheses;
        else if (parentheses == 0 && ch == '{') ++depth;
        else if (parentheses == 0 && ch == '}' && --depth == 0) return i;
    }
    return std::string_view::npos;
}

std::vector<std::string> split_top_level(std::string_view source, char separator) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    char quote = 0;
    int parentheses = 0;
    int brackets = 0;
    for (std::size_t i = 0; i < source.size(); ++i) {
        const char ch = source[i];
        if (quote) {
            if (ch == '\\' && i + 1 < source.size()) { ++i; continue; }
            if (ch == quote) quote = 0;
            continue;
        }
        if (ch == '/' && i + 1 < source.size() && source[i + 1] == '*') {
            i = skip_comment(source, i) - 1;
            continue;
        }
        if (ch == '"' || ch == '\'') { quote = ch; continue; }
        if (ch == '(') ++parentheses;
        else if (ch == ')' && parentheses > 0) --parentheses;
        else if (ch == '[') ++brackets;
        else if (ch == ']' && brackets > 0) --brackets;
        else if (ch == separator && parentheses == 0 && brackets == 0) {
            parts.push_back(trim(source.substr(start, i - start)));
            start = i + 1;
        }
    }
    parts.push_back(trim(source.substr(start)));
    return parts;
}

std::size_t find_top_level_colon(std::string_view declaration) {
    char quote = 0;
    int parentheses = 0;
    for (std::size_t i = 0; i < declaration.size(); ++i) {
        const char ch = declaration[i];
        if (quote) {
            if (ch == '\\' && i + 1 < declaration.size()) { ++i; continue; }
            if (ch == quote) quote = 0;
            continue;
        }
        if (ch == '/' && i + 1 < declaration.size() && declaration[i + 1] == '*') {
            i = skip_comment(declaration, i) - 1;
            continue;
        }
        if (ch == '"' || ch == '\'') { quote = ch; continue; }
        if (ch == '(') ++parentheses;
        else if (ch == ')' && parentheses > 0) --parentheses;
        else if (ch == ':' && parentheses == 0) return i;
    }
    return std::string_view::npos;
}

std::string remove_comments(std::string_view source) {
    std::string output;
    char quote = 0;
    for (std::size_t i = 0; i < source.size(); ++i) {
        const char ch = source[i];
        if (quote) {
            output.push_back(ch);
            if (ch == '\\' && i + 1 < source.size()) output.push_back(source[++i]);
            else if (ch == quote) quote = 0;
            continue;
        }
        if (ch == '"' || ch == '\'') { quote = ch; output.push_back(ch); continue; }
        if (ch == '/' && i + 1 < source.size() && source[i + 1] == '*') {
            i = skip_comment(source, i) - 1;
            output.push_back(' ');
            continue;
        }
        output.push_back(ch);
    }
    return output;
}

} // namespace

StyleSheet Parser::parse(std::string_view source) const {
    StyleSheet sheet;
    std::size_t position = 0;
    std::size_t source_order = 0;

    while (position < source.size()) {
        while (position < source.size() && space(source[position])) ++position;
        if (position + 1 < source.size() && source[position] == '/' &&
            source[position + 1] == '*') {
            position = skip_comment(source, position);
            continue;
        }
        if (position >= source.size()) break;

        const auto open = find_rule_open(source, position);
        if (open == std::string_view::npos) break;
        const auto close = find_rule_close(source, open);
        if (close == std::string_view::npos) break;

        const auto selector = trim(source.substr(position, open - position));
        const auto body = remove_comments(source.substr(open + 1, close - open - 1));
        position = close + 1;

        // Nested at-rules are intentionally skipped until their own grammar exists.
        if (selector.empty() || selector.front() == '@') continue;

        StyleRule rule;
        rule.selector = selector;
        rule.source_order = source_order++;

        for (const auto& declaration : split_top_level(body, ';')) {
            if (declaration.empty()) continue;
            const auto colon = find_top_level_colon(declaration);
            if (colon == std::string_view::npos) continue;

            auto property = lower(trim(std::string_view(declaration).substr(0, colon)));
            auto value = trim(std::string_view(declaration).substr(colon + 1));
            bool important = false;
            const auto bang = value.rfind("!important");
            if (bang != std::string::npos && trim(std::string_view(value).substr(bang)) == "!important") {
                important = true;
                value = trim(std::string_view(value).substr(0, bang));
            }
            if (!property.empty() && !value.empty())
                rule.declarations.push_back({std::move(property), std::move(value), important});
        }

        if (!rule.declarations.empty()) sheet.rules.push_back(std::move(rule));
    }
    return sheet;
}

} // namespace browserdirector::css
