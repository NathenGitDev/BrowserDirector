#include "browserdirector/html/dom.hpp"

#include <algorithm>
#include <cctype>

namespace browserdirector::html {
std::string Node::attribute(std::string_view key) const {
    std::string wanted(key);
    std::transform(wanted.begin(), wanted.end(), wanted.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    for (const auto& item : attributes) if (item.name == wanted) return item.value;
    return {};
}
std::string Node::text_content() const {
    if (type == NodeType::Text) return data;
    std::string result;
    for (const auto& child : children) result += child->text_content();
    return result;
}
const Node* Node::first_element(std::string_view tag) const {
    for (const auto& child : children) {
        if (child->type == NodeType::Element && child->name == tag) return child.get();
        if (const auto* nested = child->first_element(tag)) return nested;
    }
    return nullptr;
}
} // namespace browserdirector::html
