#include "browserdirector/html/parser.hpp"
#include "browserdirector/html/entities.hpp"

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
bool raw_text_element(std::string_view name) {
    return name == "script" || name == "style" || name == "textarea" || name == "title";
}
bool closes_on_start(std::string_view current, std::string_view incoming) {
    if (current == "p") {
        constexpr std::string_view blocks[] = {"address","article","aside","blockquote","div",
            "dl","fieldset","footer","form","h1","h2","h3","h4","h5","h6","header",
            "hr","main","nav","ol","p","pre","section","table","ul"};
        return std::find(std::begin(blocks), std::end(blocks), incoming) != std::end(blocks);
    }
    if (current == "li") return incoming == "li";
    if (current == "dt" || current == "dd") return incoming == "dt" || incoming == "dd";
    if (current == "option") return incoming == "option" || incoming == "optgroup";
    if (current == "optgroup") return incoming == "optgroup";
    if (current == "tr") return incoming == "tr" || incoming == "tbody" ||
        incoming == "thead" || incoming == "tfoot";
    if (current == "td" || current == "th") return incoming == "td" || incoming == "th" ||
        incoming == "tr" || incoming == "tbody" || incoming == "thead" || incoming == "tfoot";
    if (current == "thead" || current == "tbody" || current == "tfoot")
        return incoming == "tbody" || incoming == "thead" || incoming == "tfoot";
    if (current.size() == 2 && current[0] == 'h' && current[1] >= '1' && current[1] <= '6')
        return incoming.size() == 2 && incoming[0] == 'h' &&
            incoming[1] >= '1' && incoming[1] <= '6';
    return false;
}

void close_implied_elements(std::vector<Node*>& stack, std::string_view incoming) {
    if (stack.size() <= 1) return;
    for (std::size_t i = stack.size(); i > 1; --i) {
        Node* candidate = stack[i - 1];
        if (!closes_on_start(candidate->name, incoming)) continue;
        bool in_scope = true;
        if (candidate->name == "li") {
            in_scope = false;
            bool nested_list_scope = false;
            for (std::size_t j = i; j < stack.size(); ++j)
                if (stack[j]->name == "ul" || stack[j]->name == "ol") nested_list_scope = true;
            if (!nested_list_scope) {
                for (std::size_t j = i - 1; j > 0; --j) {
                    const auto& name = stack[j - 1]->name;
                    if (name == "ul" || name == "ol") { in_scope = true; break; }
                    if (name == "html") break;
                }
            }
        } else if (candidate->name == "dt" || candidate->name == "dd") {
            in_scope = false;
            bool nested_description_scope = false;
            for (std::size_t j = i; j < stack.size(); ++j)
                if (stack[j]->name == "dl") nested_description_scope = true;
            if (!nested_description_scope) {
                for (std::size_t j = i - 1; j > 0; --j) {
                    const auto& name = stack[j - 1]->name;
                    if (name == "dl") { in_scope = true; break; }
                    if (name == "html") break;
                }
            }
        }
        if (in_scope) {
            stack.resize(i - 1);
            return;
        }
    }
}
} // namespace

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
        close_implied_elements(stack, token.name);
        auto node = std::make_unique<Node>();
        node->type = NodeType::Element;
        node->name = std::move(token.name);
        node->attributes = std::move(token.attributes);
        node->parent = stack.back();
        Node* inserted = node.get();
        stack.back()->children.push_back(std::move(node));
        ++count;
        if (!token.self_closing && raw_text_element(inserted->name)) {
            auto raw = tokenizer.raw_text_until_end_tag(inserted->name);
            if (inserted->name == "textarea" || inserted->name == "title")
                raw = decode_character_references(raw);
            if (!raw.empty() && count < options_.maximum_nodes) {
                auto text = std::make_unique<Node>();
                text->type = NodeType::Text;
                text->data = std::move(raw);
                text->parent = inserted;
                inserted->children.push_back(std::move(text));
                ++count;
            }
            continue;
        }
        if (!token.self_closing && !void_element(inserted->name)) stack.push_back(inserted);
    }
    return document;
}
} // namespace browserdirector::html
