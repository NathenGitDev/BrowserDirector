#include "browserdirector/xml/parser.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace browserdirector::xml {
namespace {

bool name_start(unsigned char ch) {
    return std::isalpha(ch) || ch == '_' || ch == ':' || ch >= 0x80;
}

bool name_char(unsigned char ch) {
    return name_start(ch) || std::isdigit(ch) || ch == '-' || ch == '.';
}

void append_utf8(std::string& out, std::uint32_t cp) {
    if (cp <= 0x7F) out.push_back(static_cast<char>(cp));
    else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

bool xml_character(std::uint32_t cp) {
    return cp == 0x9 || cp == 0xA || cp == 0xD ||
        (cp >= 0x20 && cp <= 0xD7FF) ||
        (cp >= 0xE000 && cp <= 0xFFFD) ||
        (cp >= 0x10000 && cp <= 0x10FFFF);
}

bool decode_reference(std::string_view input, std::string& output) {
    if (input == "amp") output += '&';
    else if (input == "lt") output += '<';
    else if (input == "gt") output += '>';
    else if (input == "quot") output += '"';
    else if (input == "apos") output += '\'';
    else if (!input.empty() && input.front() == '#') {
        std::size_t index = 1;
        int base = 10;
        if (index < input.size() && (input[index] == 'x' || input[index] == 'X')) {
            base = 16;
            ++index;
        }
        if (index == input.size()) return false;
        std::uint32_t value = 0;
        for (; index < input.size(); ++index) {
            const unsigned char ch = static_cast<unsigned char>(input[index]);
            unsigned digit = 99;
            if (ch >= '0' && ch <= '9') digit = ch - '0';
            else if (base == 16 && ch >= 'a' && ch <= 'f') digit = ch - 'a' + 10;
            else if (base == 16 && ch >= 'A' && ch <= 'F') digit = ch - 'A' + 10;
            if (digit >= static_cast<unsigned>(base) ||
                value > (0x10FFFFU - digit) / static_cast<unsigned>(base)) return false;
            value = value * static_cast<unsigned>(base) + digit;
        }
        if (!xml_character(value)) return false;
        append_utf8(output, value);
    } else return false;
    return true;
}

class Reader {
public:
    Reader(std::string_view source, std::size_t maximum_nodes)
        : source_(source), maximum_nodes_(maximum_nodes) {}

    ParseResult run() {
        ParseResult result;
        result.document = std::make_unique<html::Node>();
        result.document->type = html::NodeType::Document;
        document_ = result.document.get();
        if (maximum_nodes_ == 0) return fail(std::move(result), "XML node limit is zero");
        skip_space();
        if (starts("<?xml")) {
            if (!processing_instruction()) return fail(std::move(result), error_);
            skip_space();
        }
        std::vector<html::Node*> stack;
        std::size_t roots = 0;
        while (position_ < source_.size()) {
            if (starts("<!--")) {
                if (!comment(stack.empty() ? document_ : stack.back()))
                    return fail(std::move(result), error_);
            } else if (starts("<?")) {
                if (!processing_instruction()) return fail(std::move(result), error_);
            } else if (starts("<![CDATA[")) {
                if (stack.empty()) return fail(std::move(result), "CDATA is not allowed outside the root element");
                if (!cdata(stack.back())) return fail(std::move(result), error_);
            } else if (starts("<!DOCTYPE") || starts("<!doctype")) {
                return fail(std::move(result), "DOCTYPE and external entity declarations are not supported");
            } else if (starts("</")) {
                if (stack.empty()) return fail(std::move(result), "Unexpected closing element");
                if (!end_element(stack)) return fail(std::move(result), error_);
            } else if (source_[position_] == '<') {
                if (stack.empty() && roots != 0)
                    return fail(std::move(result), "XML document has more than one root element");
                html::Node* inserted = nullptr;
                bool self_closing = false;
                if (!start_element(stack.empty() ? document_ : stack.back(), inserted, self_closing))
                    return fail(std::move(result), error_);
                if (stack.empty()) ++roots;
                if (!self_closing) stack.push_back(inserted);
            } else {
                const auto start = position_;
                while (position_ < source_.size() && source_[position_] != '<') ++position_;
                const auto raw = source_.substr(start, position_ - start);
                if (stack.empty()) {
                    if (std::any_of(raw.begin(), raw.end(), [](unsigned char c) {
                        return !std::isspace(c);
                    })) return fail(std::move(result), "Text is not allowed outside the root element");
                } else if (!text_node(stack.back(), raw)) {
                    return fail(std::move(result), error_);
                }
            }
            if (count_ > maximum_nodes_) return fail(std::move(result), "XML node limit exceeded");
        }
        if (!stack.empty()) return fail(std::move(result), "Unclosed element: " + stack.back()->name);
        if (roots != 1) return fail(std::move(result), "XML document must contain exactly one root element");
        result.success = true;
        result.error_offset = position_;
        return result;
    }

private:
    std::string_view source_;
    std::size_t position_{0};
    std::size_t maximum_nodes_;
    std::size_t count_{1};
    html::Node* document_{nullptr};
    std::string error_;

    bool starts(std::string_view value) const {
        return source_.substr(position_, value.size()) == value;
    }
    void skip_space() {
        while (position_ < source_.size() &&
            (source_[position_] == ' ' || source_[position_] == '\t' ||
             source_[position_] == '\r' || source_[position_] == '\n')) ++position_;
    }
    ParseResult fail(ParseResult result, std::string message) {
        result.success = false;
        result.error = std::move(message);
        result.error_offset = position_;
        return result;
    }
    bool read_name(std::string& name) {
        if (position_ >= source_.size() ||
            !name_start(static_cast<unsigned char>(source_[position_]))) return false;
        const auto start = position_++;
        while (position_ < source_.size() &&
            name_char(static_cast<unsigned char>(source_[position_]))) ++position_;
        name.assign(source_.substr(start, position_ - start));
        return true;
    }
    bool decoded(std::string_view raw, std::string& output, bool attribute_value) {
        for (std::size_t i = 0; i < raw.size();) {
            if (raw[i] != '&') {
                if (raw[i] == '<' && attribute_value) return false;
                output.push_back(raw[i++]);
                continue;
            }
            const auto semi = raw.find(';', i + 1);
            if (semi == std::string_view::npos ||
                !decode_reference(raw.substr(i + 1, semi - i - 1), output)) return false;
            i = semi + 1;
        }
        return true;
    }
    bool add_node(html::Node* parent, std::unique_ptr<html::Node> node,
                  html::Node*& inserted) {
        if (count_ >= maximum_nodes_) {
            error_ = "XML node limit exceeded";
            return false;
        }
        node->parent = parent;
        inserted = node.get();
        parent->children.push_back(std::move(node));
        ++count_;
        return true;
    }
    bool start_element(html::Node* parent, html::Node*& inserted, bool& self_closing) {
        ++position_;
        auto node = std::make_unique<html::Node>();
        node->type = html::NodeType::Element;
        if (!read_name(node->name)) {
            error_ = "Invalid element name";
            return false;
        }
        while (position_ < source_.size()) {
            skip_space();
            if (starts("/>")) {
                position_ += 2;
                self_closing = true;
                return add_node(parent, std::move(node), inserted);
            }
            if (position_ < source_.size() && source_[position_] == '>') {
                ++position_;
                self_closing = false;
                return add_node(parent, std::move(node), inserted);
            }
            html::Attribute attribute;
            if (!read_name(attribute.name)) {
                error_ = "Invalid attribute name";
                return false;
            }
            if (std::any_of(node->attributes.begin(), node->attributes.end(),
                [&](const html::Attribute& existing) { return existing.name == attribute.name; })) {
                error_ = "Duplicate attribute: " + attribute.name;
                return false;
            }
            skip_space();
            if (position_ >= source_.size() || source_[position_] != '=') {
                error_ = "Expected '=' after attribute name";
                return false;
            }
            ++position_;
            skip_space();
            if (position_ >= source_.size() ||
                (source_[position_] != '"' && source_[position_] != '\'')) {
                error_ = "XML attribute values must be quoted";
                return false;
            }
            const char quote = source_[position_++];
            const auto start = position_;
            while (position_ < source_.size() && source_[position_] != quote) ++position_;
            if (position_ >= source_.size()) {
                error_ = "Unterminated attribute value";
                return false;
            }
            if (!decoded(source_.substr(start, position_ - start), attribute.value, true)) {
                error_ = "Invalid entity or '<' in attribute value";
                return false;
            }
            ++position_;
            node->attributes.push_back(std::move(attribute));
        }
        error_ = "Unterminated start element";
        return false;
    }
    bool end_element(std::vector<html::Node*>& stack) {
        position_ += 2;
        std::string name;
        if (!read_name(name)) {
            error_ = "Invalid closing element name";
            return false;
        }
        skip_space();
        if (position_ >= source_.size() || source_[position_] != '>') {
            error_ = "Malformed closing element";
            return false;
        }
        ++position_;
        if (stack.back()->name != name) {
            error_ = "Mismatched closing element: expected </" + stack.back()->name +
                "> but found </" + name + ">";
            return false;
        }
        stack.pop_back();
        return true;
    }
    bool text_node(html::Node* parent, std::string_view raw) {
        std::string value;
        if (!decoded(raw, value, false)) {
            error_ = "Unknown or malformed XML entity reference";
            return false;
        }
        if (value.empty()) return true;
        auto node = std::make_unique<html::Node>();
        node->type = html::NodeType::Text;
        node->data = std::move(value);
        html::Node* ignored = nullptr;
        return add_node(parent, std::move(node), ignored);
    }
    bool comment(html::Node* parent) {
        position_ += 4;
        const auto end = source_.find("-->", position_);
        if (end == std::string_view::npos) {
            error_ = "Unterminated XML comment";
            return false;
        }
        const auto body = source_.substr(position_, end - position_);
        if (body.find("--") != std::string_view::npos) {
            error_ = "XML comments cannot contain '--'";
            return false;
        }
        auto node = std::make_unique<html::Node>();
        node->type = html::NodeType::Comment;
        node->data = std::string(body);
        position_ = end + 3;
        html::Node* ignored = nullptr;
        return add_node(parent, std::move(node), ignored);
    }
    bool cdata(html::Node* parent) {
        position_ += 9;
        const auto end = source_.find("]]>", position_);
        if (end == std::string_view::npos) {
            error_ = "Unterminated CDATA section";
            return false;
        }
        auto node = std::make_unique<html::Node>();
        node->type = html::NodeType::Text;
        node->data = std::string(source_.substr(position_, end - position_));
        position_ = end + 3;
        html::Node* ignored = nullptr;
        return add_node(parent, std::move(node), ignored);
    }
    bool processing_instruction() {
        const auto end = source_.find("?>", position_ + 2);
        if (end == std::string_view::npos) {
            error_ = "Unterminated processing instruction";
            return false;
        }
        position_ = end + 2;
        return true;
    }
};

} // namespace

Parser::Parser(ParseOptions options) : options_(options) {}

ParseResult Parser::parse(std::string_view source) const {
    if (source.size() > options_.maximum_input_bytes) {
        ParseResult result;
        result.document = std::make_unique<html::Node>();
        result.document->type = html::NodeType::Document;
        result.error = "XML input byte limit exceeded";
        return result;
    }
    return Reader(source, options_.maximum_nodes).run();
}

} // namespace browserdirector::xml
