#include "browserdirector/layout/layout.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>
#include <unordered_map>

namespace browserdirector::layout {
namespace {

using StyleMap = std::unordered_map<const html::Node*, css::ComputedStyle>;

std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

double number(const std::string& value, double fallback = 0.0) {
    if (value.empty()) return fallback;
    char* end = nullptr;
    const double parsed = std::strtod(value.c_str(), &end);
    return end == value.c_str() || !std::isfinite(parsed) ? fallback : parsed;
}

double length(const std::string& value, double reference, double fallback = 0.0) {
    const auto text = trim(value);
    if (text.empty() || text == "auto") return fallback;
    if (text.back() == '%') return reference * number(text.substr(0, text.size() - 1)) / 100.0;
    if (text.size() >= 2 && text.substr(text.size() - 2) == "px")
        return number(text.substr(0, text.size() - 2), fallback);
    return number(text, fallback);
}

std::vector<std::string> words(const std::string& value) {
    std::vector<std::string> result;
    std::size_t pos = 0;
    while (pos < value.size()) {
        while (pos < value.size() && std::isspace(static_cast<unsigned char>(value[pos]))) ++pos;
        if (pos == value.size()) break;
        auto end = pos;
        while (end < value.size() && !std::isspace(static_cast<unsigned char>(value[end]))) ++end;
        result.push_back(value.substr(pos, end - pos));
        pos = end;
    }
    return result;
}

Edges edge_values(const css::ComputedStyle& style, const std::string& property, double reference) {
    const auto found = style.find(property);
    if (found == style.end()) return {};
    const auto parts = words(found->second);
    if (parts.empty() || parts.size() > 4) return {};
    std::vector<double> values;
    for (const auto& part : parts) values.push_back(length(part, reference));
    if (values.size() == 1) return {values[0], values[0], values[0], values[0]};
    if (values.size() == 2) return {values[0], values[1], values[0], values[1]};
    if (values.size() == 3) return {values[0], values[1], values[2], values[1]};
    return {values[0], values[1], values[2], values[3]};
}

double side_value(const css::ComputedStyle& style, const std::string& property,
                  const std::string& side, double reference, double fallback) {
    const auto found = style.find(property + "-" + side);
    return found == style.end() ? fallback : length(found->second, reference, fallback);
}

Edges border_values(const css::ComputedStyle& style, double reference) {
    auto result = edge_values(style, "border-width", reference);
    const auto shorthand = style.find("border");
    if (shorthand != style.end()) {
        for (const auto& part : words(shorthand->second)) {
            if (part.find("px") != std::string::npos ||
                (!part.empty() && std::isdigit(static_cast<unsigned char>(part[0])))) {
                const double all = length(part, reference);
                result = {all, all, all, all};
                break;
            }
        }
    }
    result.top = side_value(style, "border", "top-width", reference,
        side_value(style, "border", "top", reference, result.top));
    result.right = side_value(style, "border", "right-width", reference,
        side_value(style, "border", "right", reference, result.right));
    result.bottom = side_value(style, "border", "bottom-width", reference,
        side_value(style, "border", "bottom", reference, result.bottom));
    result.left = side_value(style, "border", "left-width", reference,
        side_value(style, "border", "left", reference, result.left));
    return result;
}

const css::ComputedStyle& style_for(const html::Node& node, const StyleMap& styles) {
    static const css::ComputedStyle empty;
    const auto found = styles.find(&node);
    return found == styles.end() ? empty : found->second;
}

bool hidden_element(const html::Node& node) {
    return node.name == "head" || node.name == "title" || node.name == "style" ||
        node.name == "script" || node.name == "meta" || node.name == "link" ||
        node.name == "noscript";
}

bool is_block(const html::Node& node, const css::ComputedStyle& style) {
    const auto display = style.find("display");
    if (display != style.end())
        return display->second == "block" || display->second == "list-item" ||
            display->second == "table" || display->second == "flex";
    return node.name == "html" || node.name == "body" || node.name == "div" ||
        node.name == "p" || node.name == "section" || node.name == "article" ||
        node.name == "header" || node.name == "footer" || node.name == "main" ||
        node.name == "h1" || node.name == "h2" || node.name == "h3" ||
        node.name == "h4" || node.name == "h5" || node.name == "h6" ||
        node.name == "ul" || node.name == "ol" || node.name == "li" ||
        node.name == "table" || node.name == "form" || node.name == "blockquote" ||
        node.name == "pre" || node.name == "hr";
}

double font_size(const css::ComputedStyle& style) {
    const auto found = style.find("font-size");
    return found == style.end() ? 16.0 : std::max(1.0, length(found->second, 16.0, 16.0));
}

double line_height(const css::ComputedStyle& style, double size) {
    const auto found = style.find("line-height");
    if (found == style.end() || found->second == "normal") return size * 1.2;
    const auto value = trim(found->second);
    if (value.find("px") != std::string::npos) return std::max(size, length(value, size));
    const double multiplier = number(value, 1.2);
    return multiplier > 0.0 ? std::max(size, multiplier * size) : size * 1.2;
}

struct LineBuilder {
    LayoutResult& result;
    double origin_x;
    double y;
    double max_width;
    double cursor_x;
    double height{0.0};
    std::size_t first_fragment;
    bool has_content{false};\n    bool pending_space{false};

    LineBuilder(LayoutResult& output, double x, double top, double width)
        : result(output), origin_x(x), y(top), max_width(std::max(1.0, width)),
          cursor_x(x), first_fragment(output.text_fragments.size()) {}

    void reset(double top) {\n        y = top;\n        cursor_x = origin_x;\n        height = 0.0;\n        first_fragment = result.text_fragments.size();\n        has_content = false;\n        pending_space = false;\n    }\n\n    void flush(bool force = false) {
        if (!has_content && !force) return;
        result.lines.push_back({{origin_x, y, cursor_x - origin_x, std::max(1.0, height)},
            first_fragment, result.text_fragments.size() - first_fragment});
        y += std::max(1.0, height);
        cursor_x = origin_x;
        height = 0.0;
        first_fragment = result.text_fragments.size();
        has_content = false;
    }

    void add_word(const html::Node& text_node, const std::string& word,
                  const css::ComputedStyle& style) {
        if (word.empty()) return;
        const double size = font_size(style);
        const double glyph_width = size * 0.5;
        const double word_width = static_cast<double>(word.size()) * glyph_width;
        const double gap_width = size * 0.25;
        if (has_content && cursor_x + gap_width + word_width > origin_x + max_width)
            flush();
        if (has_content) cursor_x += gap_width;
        const double usable_width = std::max(glyph_width, origin_x + max_width - cursor_x);
        if (word_width <= usable_width) {
            result.text_fragments.push_back({&text_node, word,
                {cursor_x, y, word_width, line_height(style, size)}});
            cursor_x += word_width;
        } else {
            std::string piece;
            for (char ch : word) {
                const double char_width = glyph_width;
                if (!piece.empty() && cursor_x + char_width > origin_x + max_width) {
                    result.text_fragments.push_back({&text_node, piece,
                        {cursor_x - static_cast<double>(piece.size()) * glyph_width, y,
                         static_cast<double>(piece.size()) * glyph_width, line_height(style, size)}});
                    flush();
                    piece.clear();
                }
                piece += ch;
                cursor_x += char_width;
                height = std::max(height, line_height(style, size));
                has_content = true;
            }
            if (!piece.empty()) {
                const double piece_width = static_cast<double>(piece.size()) * glyph_width;
                result.text_fragments.push_back({&text_node, piece,
                    {cursor_x - piece_width, y, piece_width, line_height(style, size)}});
            }
        }
        height = std::max(height, line_height(style, size));
        has_content = true;
    }

    void add_text(const html::Node& node, const css::ComputedStyle& style) {
        std::string word;
        bool pending_space = false;
        for (unsigned char ch : node.data) {
            if (std::isspace(ch)) {
                if (!word.empty()) {
                    add_word(node, word, style);
                    word.clear();
                }
                pending_space = true;
            } else {
                if (pending_space && has_content && cursor_x > origin_x)
                    cursor_x += font_size(style) * 0.25;
                pending_space = false;
                word += static_cast<char>(ch);
            }
        }
        if (!word.empty()) add_word(node, word, style);
    }
};

void append_inline(const html::Node& node, const css::ComputedStyle& inherited_style,
                   const StyleMap& styles, LineBuilder& line) {
    if (node.type == html::NodeType::Text) {
        line.add_text(node, inherited_style);
        return;
    }
    if (node.type != html::NodeType::Element || hidden_element(node)) return;
    const auto& style = style_for(node, styles);
    const auto display = style.find("display");
    if (display != style.end() && display->second == "none") return;
    if (node.name == "br") {
        line.flush(true);
        return;
    }
    for (const auto& child : node.children) append_inline(*child, style, styles, line);
}

double layout_node(const html::Node& node, double x, double y, double available_width,
                   const StyleMap& styles, LayoutResult& result) {
    if (node.type != html::NodeType::Element || hidden_element(node)) return 0.0;
    const auto& style = style_for(node, styles);
    const auto display = style.find("display");
    if (display != style.end() && display->second == "none") return 0.0;

    const auto margin = edge_values(style, "margin", available_width);
    const auto padding = edge_values(style, "padding", available_width);
    const auto border = border_values(style, available_width);
    const auto width_it = style.find("width");
    const bool auto_width = width_it == style.end() || width_it->second == "auto";
    const double horizontal_extras = margin.left + margin.right + padding.left +
        padding.right + border.left + border.right;
    double content_width = auto_width
        ? std::max(0.0, available_width - horizontal_extras)
        : std::max(0.0, length(width_it->second, available_width));
    const auto sizing = style.find("box-sizing");
    if (!auto_width && sizing != style.end() && sizing->second == "border-box")
        content_width = std::max(0.0, content_width - padding.left - padding.right -
            border.left - border.right);

    const double content_x = x + margin.left + border.left + padding.left;
    const double content_y = y + margin.top + border.top + padding.top;
    double content_height = 0.0;

    if (!is_block(node, style)) {
        LineBuilder inline_line(result, content_x, content_y, content_width);
        for (const auto& child : node.children) append_inline(*child, style, styles, inline_line);
        inline_line.flush();
        content_height = inline_line.y - content_y;
    } else {
        double block_y = content_y;
        LineBuilder line(result, content_x, block_y, content_width);
        for (const auto& child : node.children) {
            if (child->type == html::NodeType::Element && !hidden_element(*child) &&
                is_block(*child, style_for(*child, styles))) {
                line.flush();
                block_y = line.y;
                block_y += layout_node(*child, content_x, block_y, content_width, styles, result);
                line.reset(block_y);
            } else {
                append_inline(*child, style, styles, line);
            }
        }
        line.flush();
        content_height = line.y - content_y;
    }

    const auto height_it = style.find("height");
    if (height_it != style.end() && height_it->second != "auto")
        content_height = std::max(0.0, length(height_it->second, 0.0, content_height));
    const auto min_height = style.find("min-height");
    if (min_height != style.end())
        content_height = std::max(content_height, length(min_height->second, 0.0));

    LayoutBox box;
    box.node = &node;
    box.margin = margin;
    box.border = border;
    box.padding = padding;
    box.content = {content_x, content_y, content_width, content_height};
    box.border_box = {x + margin.left, y + margin.top,
        border.left + padding.left + content_width + padding.right + border.right,
        border.top + padding.top + content_height + padding.bottom + border.bottom};
    result.boxes.push_back(box);
    return margin.top + box.border_box.height + margin.bottom;
}

} // namespace

LayoutResult LayoutEngine::layout(const html::Node& document,
                                  const std::vector<css::StyledNode>& styles,
                                  double viewport_width) const {
    LayoutResult result;
    result.viewport_width = std::max(0.0, viewport_width);
    StyleMap style_map;
    for (const auto& item : styles) if (item.node) style_map[item.node] = item.properties;

    double cursor_y = 0.0;
    for (const auto& child : document.children) {
        if (child->type == html::NodeType::Element)
            cursor_y += layout_node(*child, 0.0, cursor_y, result.viewport_width,
                                    style_map, result);
    }
    result.document_height = cursor_y;
    return result;
}

} // namespace browserdirector::layout
