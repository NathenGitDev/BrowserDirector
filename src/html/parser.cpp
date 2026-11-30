#include "browserdirector/html/parser.hpp"

#include <algorithm>
#include <cctype>
#include <vector>

namespace browserdirector::html {
namespace {
bool void_element(std::string_view name) {
    constexpr std::string_view names[] = {"area","base","br","col","embed","hr","img","input",
        "link","meta","param","source","wbr","frame","isindex"};
    return std::find(std::begin(names), std::end(names), name) != std::end(names);
}
bool closes_on_start(std::string_view current, std::string_view incoming) {
    if (current == "p") return incoming == "p" || incoming == "div" || incoming == "table" ||
        incoming == "h1" || incoming == "h2" || incoming == "h3" || incoming == "ul" ||
        incoming == "ol" || incoming == "form";
    if (current == "li") return incoming == "li";
    if (current == "dt" || current == "dd") return incoming == "dt" || incoming == "dd";
    if (current == "option") return incoming == "option";
    if (current == "tr") return incoming == "tr";
    if (current == "td" || current == "th") return incoming == "td" || incoming == "th";
    return false;
}
}
Parser::Parser(ParseOptions options) : options_(options) {}
std::unique_ptr<Node> Parser::parse(std::string_view source) const {
    auto document = std::make_unique<Node>();
    document->type = NodeType::Document;
    if (source.size() > options_.maximum_input_bytes) return document;
    std::vector<Node*> stack{document.get()};
    Tokenizer tokenizer(source);
    std::size_t count = 1;
    while (count < options_.maximum_nodes) {
        Token token = tokenizer.next();
        if (token.type == TokenType::EndOfFile) break;
        if (token.type == TokenType::Comment || token.type == TokenType::Text) {
            if (token.data.empty()) continue;
            auto node = std::make_unique<Node>();
            node->type = token.type == TokenType::Text ? NodeType::Text : NodeType::Comment;
            node->data = std::move(token.data);
            node->parent = stack.back();
            stack.back()->children.push_back(std::move(node));
            ++count;
            continue;
        }
        if (token.type == TokenType::Doctype) continue;
        if (token.type == TokenType::EndTag) {
            for (std::size_t i = stack.size(); i > 1; --i) {
                if (stack[i - 1]->name == token.name) { stack.resize(i - 1); break; }
            }
            continue;
        }
        if (token.type != TokenType::StartTag || token.name.empty()) continue;
        if (token.name == "html" || token.name == "head" || token.name == "body") {
            // Explicit structural tags are retained; omitted tags remain tolerated.
        }
        if (closes_on_start(stack.back()->name, token.name)) stack.pop_back();
        auto node = std::make_unique<Node>();
        node->type = NodeType::Element;
        node->name = std::move(token.name);
        node->attributes = std::move(token.attributes);
        node->parent = stack.back();
        Node* inserted = node.get();
        stack.back()->children.push_back(std::move(node));
        ++count;
        if (!token.self_closing && !void_element(inserted->name)) stack.push_back(inserted);
    }
    return document;
}
} // namespace browserdirector::html
