#pragma once

#include "browserdirector/html/tokenizer.hpp"

#include <memory>
#include <string>
#include <vector>

namespace browserdirector::html {

enum class NodeType { Document, Element, Text, Comment };
struct Node {
    NodeType type{NodeType::Element};
    std::string name;
    std::string data;
    std::vector<Attribute> attributes;
    std::vector<std::unique_ptr<Node>> children;
    Node* parent{nullptr};

    [[nodiscard]] std::string attribute(std::string_view key) const;
    [[nodiscard]] std::string text_content() const;
    [[nodiscard]] const Node* first_element(std::string_view tag) const;
};

} // namespace browserdirector::html
