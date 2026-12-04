#include "browserdirector/css/selector.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <tuple>
#include <string>
#include <string_view>
#include <vector>

namespace browserdirector::css {
namespace {

std::string trim(std::string_view value) {
    std::size_t first = 0;
    while (first < value.size() && std::isspace(static_cast<unsigned char>(value[first]))) ++first;
    std::size_t last = value.size();
    while (last > first && std::isspace(static_cast<unsigned char>(value[last - 1]))) --last;
    return std::string(value.substr(first, last - first));
}

std::vector<std::string> split_groups(std::string_view source) {
    std::vector<std::string> groups;
    std::size_t start = 0;
    char quote = 0;
    int brackets = 0;
    int parentheses = 0;
    for (std::size_t i = 0; i < source.size(); ++i) {
        const char ch = source[i];
        if (quote) {
            if (ch == '\\' && i + 1 < source.size()) { ++i; continue; }
            if (ch == quote) quote = 0;
            continue;
        }
        if (ch == '"' || ch == '\'') { quote = ch; continue; }
        if (ch == '[') ++brackets;
        else if (ch == ']' && brackets > 0) --brackets;
        else if (ch == '(') ++parentheses;
        else if (ch == ')' && parentheses > 0) --parentheses;
        else if (ch == ',' && brackets == 0 && parentheses == 0) {
            groups.push_back(trim(source.substr(start, i - start)));
            start = i + 1;
        }
    }
    groups.push_back(trim(source.substr(start)));
    return groups;
}

std::vector<std::string> split_chain(std::string_view selector) {
    std::vector<std::string> parts;
    std::string part;
    char quote = 0;
    int brackets = 0;
    int parentheses = 0;
    auto flush = [&] {
        if (!part.empty()) {
            parts.push_back(std::move(part));
            part.clear();
        }
    };
    for (std::size_t i = 0; i < selector.size(); ++i) {
        const char ch = selector[i];
        if (quote) {
            part.push_back(ch);
            if (ch == '\\' && i + 1 < selector.size()) part.push_back(selector[++i]);
            else if (ch == quote) quote = 0;
            continue;
        }
        if (ch == '"' || ch == '\'') { quote = ch; part.push_back(ch); continue; }
        if (ch == '[') ++brackets;
        else if (ch == ']' && brackets > 0) --brackets;
        else if (ch == '(') ++parentheses;
        else if (ch == ')' && parentheses > 0) --parentheses;
        if (brackets == 0 && parentheses == 0 && std::isspace(static_cast<unsigned char>(ch))) {
            flush();
            continue;
        }
        if (brackets == 0 && parentheses == 0 && ch == '>') {
            flush();
            parts.emplace_back(">");
            continue;
        }
        part.push_back(ch);
    }
    flush();
    return parts;
}

bool has_class(const html::Node& node, const std::string& name) {
    const auto classes = node.attribute("class");
    std::size_t position = 0;
    while (position < classes.size()) {
        while (position < classes.size() &&
            std::isspace(static_cast<unsigned char>(classes[position]))) ++position;
        const auto end = classes.find_first_of(" \t\r\n", position);
        if (classes.substr(position, end == std::string::npos
                ? classes.size() - position : end - position) == name) return true;
        if (end == std::string::npos) break;
        position = end + 1;
    }
    return false;
}

std::size_t element_index(const html::Node& node, bool from_end = false) {
    if (!node.parent) return 0;
    std::vector<const html::Node*> elements;
    for (const auto& child : node.parent->children)
        if (child->type == html::NodeType::Element) elements.push_back(child.get());
    const auto found = std::find(elements.begin(), elements.end(), &node);
    if (found == elements.end()) return 0;
    const auto index = static_cast<std::size_t>(found - elements.begin());
    return from_end ? elements.size() - index : index + 1;
}

bool attribute_match(const html::Node& node, std::string_view expression) {
    const auto value = trim(expression);
    constexpr std::string_view operators[] = {"~=", "|=", "^=", "$=", "*=", "="};
    std::size_t op_position = std::string::npos;
    std::string_view op;
    char quote = 0;
    for (std::size_t i = 0; i < value.size(); ++i) {
        const char ch = value[i];
        if (quote) {
            if (ch == '\\' && i + 1 < value.size()) { ++i; continue; }
            if (ch == quote) quote = 0;
            continue;
        }
        if (ch == '"' || ch == '\'') { quote = ch; continue; }
        for (const auto candidate : operators) {
            if (value.substr(i, candidate.size()) == candidate) {
                op_position = i;
                op = candidate;
                break;
            }
        }
        if (op_position != std::string::npos) break;
    }

    const std::string name = trim(op_position == std::string::npos
        ? std::string_view(value) : std::string_view(value).substr(0, op_position));
    if (name.empty()) return false;
    const auto found = std::find_if(node.attributes.begin(), node.attributes.end(),
        [&](const html::Attribute& attribute) { return attribute.name == name; });
    if (found == node.attributes.end()) return false;
    if (op_position == std::string::npos) return true;

    auto expected = trim(std::string_view(value).substr(op_position + op.size()));
    bool insensitive = false;
    if (expected.size() >= 2 && std::isspace(static_cast<unsigned char>(expected[expected.size()-2])) &&
        (expected.back() == 'i' || expected.back() == 'I')) {
        insensitive = true;
        expected = trim(std::string_view(expected).substr(0, expected.size() - 2));
    }
    if (expected.size() >= 2 &&
        ((expected.front() == '"' && expected.back() == '"') ||
         (expected.front() == '\'' && expected.back() == '\'')))
        expected = expected.substr(1, expected.size() - 2);

    std::string actual = found->value;
    if (insensitive) {
        std::transform(actual.begin(), actual.end(), actual.begin(),
            [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        std::transform(expected.begin(), expected.end(), expected.begin(),
            [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    }
    if (op == "=") return actual == expected;
    if (op == "~=") {
        std::size_t p = 0;
        while (p < actual.size()) {
            while (p < actual.size() && std::isspace(static_cast<unsigned char>(actual[p]))) ++p;
            const auto e = actual.find_first_of(" \t\r\n", p);
            if (actual.substr(p, e == std::string::npos ? actual.size() - p : e - p) == expected)
                return !expected.empty();
            if (e == std::string::npos) break;
            p = e + 1;
        }
        return false;
    }
    if (op == "|=") return actual == expected ||
        (actual.size() > expected.size() && actual.compare(0, expected.size(), expected) == 0 &&
         actual[expected.size()] == '-');
    if (op == "^=") return !expected.empty() && actual.rfind(expected, 0) == 0;
    if (op == "$=") return !expected.empty() && actual.size() >= expected.size() &&
        actual.compare(actual.size() - expected.size(), expected.size(), expected) == 0;
    return !expected.empty() && actual.find(expected) != std::string::npos;
}

bool pseudo_match(const html::Node& node, std::string_view expression) {
    const auto open = expression.find('(');
    const auto name = expression.substr(0, open);
    const auto argument = open == std::string_view::npos
        ? std::string{} : trim(expression.substr(open + 1,
            expression.size() > open + 1 && expression.back() == ')'
                ? expression.size() - open - 2 : expression.size() - open - 1));
    if (name == "root") return node.parent && node.parent->type == html::NodeType::Document;
    if (name == "first-child") return element_index(node) == 1;
    if (name == "last-child") return element_index(node, true) == 1;
    if (name == "only-child") return element_index(node) == 1 && element_index(node, true) == 1;
    if (name == "empty") {
        return std::none_of(node.children.begin(), node.children.end(), [](const auto& child) {
            return child->type == html::NodeType::Element ||
                (child->type == html::NodeType::Text && !child->data.empty());
        });
    }
    if (name == "nth-child") {
        const auto index = static_cast<long long>(element_index(node));
        if (argument == "odd") return index % 2 == 1;
        if (argument == "even") return index % 2 == 0;
        char* end = nullptr;
        const auto exact = std::strtoll(argument.c_str(), &end, 10);
        return end != argument.c_str() && *end == '\0' && index == exact;
    }
    return false;
}

bool compound(const html::Node& node, std::string_view selector) {
    if (node.type != html::NodeType::Element) return false;
    std::size_t i = 0;
    if (i < selector.size() && selector[i] == '*') ++i;
    else if (i < selector.size() &&
        (std::isalpha(static_cast<unsigned char>(selector[i])) || selector[i] == '_' ||
         static_cast<unsigned char>(selector[i]) >= 0x80)) {
        const auto begin = i++;
        while (i < selector.size() &&
            (std::isalnum(static_cast<unsigned char>(selector[i])) || selector[i] == '-' ||
             selector[i] == '_' || static_cast<unsigned char>(selector[i]) >= 0x80)) ++i;
        if (node.name != selector.substr(begin, i - begin)) return false;
    }

    while (i < selector.size()) {
        const char marker = selector[i++];
        if (marker == '#' || marker == '.') {
            const auto begin = i;
            while (i < selector.size() &&
                (std::isalnum(static_cast<unsigned char>(selector[i])) ||
                 selector[i] == '-' || selector[i] == '_')) ++i;
            const std::string name(selector.substr(begin, i - begin));
            if (name.empty()) return false;
            if (marker == '#' && node.attribute("id") != name) return false;
            if (marker == '.' && !has_class(node, name)) return false;
        } else if (marker == '[') {
            const auto begin = i;
            char quote = 0;
            while (i < selector.size()) {
                const char ch = selector[i];
                if (quote) {
                    if (ch == '\\' && i + 1 < selector.size()) { i += 2; continue; }
                    if (ch == quote) quote = 0;
                } else if (ch == '"' || ch == '\'') quote = ch;
                else if (ch == ']') break;
                ++i;
            }
            if (i >= selector.size() || !attribute_match(node, selector.substr(begin, i - begin)))
                return false;
            ++i;
        } else if (marker == ':') {
            const auto begin = i;
            while (i < selector.size() &&
                (std::isalpha(static_cast<unsigned char>(selector[i])) || selector[i] == '-')) ++i;
            if (begin == i) return false;
            if (i < selector.size() && selector[i] == '(') {
                int depth = 1;
                const auto argument_begin = ++i;
                while (i < selector.size() && depth > 0) {
                    if (selector[i] == '(') ++depth;
                    else if (selector[i] == ')') --depth;
                    if (depth > 0) ++i;
                }
                if (depth != 0) return false;
                ++i;
                if (!pseudo_match(node, std::string(selector.substr(begin, i - begin)))) return false;
                (void)argument_begin;
            } else if (!pseudo_match(node, selector.substr(begin, i - begin))) return false;
        } else return false;
    }
    return true;
}

bool match_chain(const html::Node& node, const std::vector<std::string>& parts, int index) {
    if (index < 0 || !compound(node, parts[static_cast<std::size_t>(index)])) return false;
    if (index == 0) return true;
    if (index >= 2 && parts[static_cast<std::size_t>(index - 1)] == ">")
        return node.parent && match_chain(*node.parent, parts, index - 2);
    const auto* parent = node.parent;
    while (parent) {
        if (match_chain(*parent, parts, index - 1)) return true;
        parent = parent->parent;
    }
    return false;
}

Specificity single_specificity(std::string_view selector) {
    Specificity result;
    char quote = 0;
    int brackets = 0;
    int parentheses = 0;
    for (std::size_t i = 0; i < selector.size(); ++i) {
        const char ch = selector[i];
        if (quote) {
            if (ch == '\\' && i + 1 < selector.size()) { ++i; continue; }
            if (ch == quote) quote = 0;
            continue;
        }
        if (ch == '"' || ch == '\'') { quote = ch; continue; }
        if (ch == '[') { ++result.classes; ++brackets; continue; }
        if (ch == ']' && brackets > 0) { --brackets; continue; }
        if (ch == '(') { ++parentheses; continue; }
        if (ch == ')' && parentheses > 0) { --parentheses; continue; }
        if (brackets || parentheses) continue;
        if (ch == '#') ++result.ids;
        else if (ch == '.' || ch == ':') ++result.classes;
        else if (std::isalpha(static_cast<unsigned char>(ch)) &&
            (i == 0 || selector[i - 1] == ' ' || selector[i - 1] == '>' ||
             selector[i - 1] == ',')) ++result.types;
    }
    return result;
}

} // namespace

Specificity selector_specificity(std::string_view selector) {
    Specificity best;
    for (const auto& group : split_groups(selector)) {
        const auto current = single_specificity(group);
        if (std::tie(current.ids, current.classes, current.types) >
            std::tie(best.ids, best.classes, best.types)) best = current;
    }
    return best;
}

Specificity matching_selector_specificity(const html::Node& node, std::string_view selector) {
    Specificity best;
    for (const auto& group : split_groups(selector)) {
        const auto parts = split_chain(group);
        if (parts.empty() || !match_chain(node, parts, static_cast<int>(parts.size()) - 1))
            continue;
        const auto current = single_specificity(group);
        if (std::tie(current.ids, current.classes, current.types) >
            std::tie(best.ids, best.classes, best.types)) best = current;
    }
    return best;
}

bool matches_selector(const html::Node& node, std::string_view selector) {
    for (const auto& group : split_groups(selector)) {
        const auto parts = split_chain(group);
        if (!parts.empty() && match_chain(node, parts, static_cast<int>(parts.size()) - 1))
            return true;
    }
    return false;
}

} // namespace browserdirector::css
