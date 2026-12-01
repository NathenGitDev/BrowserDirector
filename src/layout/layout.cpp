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
    const auto first = value.find_first_not_of(" \\t\\r\\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \\t\\r\\n");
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

bool is_block(const html::Node& node, const css::ComputedStyle& style) {
    const auto display = style.find("display");
    if (display != style.end()) return display->second == "block" || display->second == "list-item";
    return node.name == "html" || node.name == "body" || node.name == "div" ||
        node.name == "p" || node.name == "section" || node.name == "article" ||
        node.name == "header" || node.name == "footer" || node.name == "main" ||
        node.name == "h1" || node.name == "h2" || node.name == "h3" ||
        node.name == "ul" || node.name == "ol" || node.name == "li" ||
        node.name == "table" || node.name == "form" || node.name == "blockquote";
}

double estimated_text_width(const html::Node& node) {
    return static_cast<double>(node.text_content().size()) * 8.0;
}

double layout_node(const html::Node& node, double x, double y, double available_width,
                   const StyleMap& styles, LayoutResult& result) {
    if (node.type != html::NodeType::Element) return 0.0;
    const auto& style = style_for(node, styles);
    const auto display = style.find("display");
    if (display != style.end() && display->second == "none") return 0.0;

    const bool block = is_block(node, style);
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

    if (!block) {
        content_width = auto_width
            ? std::min(std::max(estimated_text_width(node), 8.0),
                       std::max(8.0, available_width - horizontal_extras))
            : content_width;
        content_height = 18.0;
    } else {
        double block_y = content_y;
        double inline_x = content_x;
        double inline_line_height = 0.0;
        for (const auto& child : node.children) {
            if (child->type != html::NodeType::Element) continue;
            const auto& child_style = style_for(*child, styles);
            const bool child_block = is_block(*child, child_style);
            if (child_block) {
                if (inline_x > content_x) {
                    block_y += inline_line_height;
                    inline_x = content_x;
                    inline_line_height = 0.0;
                }
                const double child_height = layout_node(*child, content_x, block_y,
                    content_width, styles, result);
                block_y += child_height;
            } else {
                const double child_width = std::min(
                    std::max(estimated_text_width(*child), 8.0), content_width);
                if (inline_x > content_x && inline_x + child_width > content_x + content_width) {
                    block_y += std::max(18.0, inline_line_height);
                    inline_x = content_x;
                    inline_line_height = 0.0;
                }
                const double child_height = layout_node(*child, inline_x, block_y,
                    std::max(8.0, content_x + content_width - inline_x), styles, result);
                inline_x += child_width;
                inline_line_height = std::max(inline_line_height, child_height);
            }
        }
        if (inline_x > content_x) block_y += inline_line_height;
        content_height = std::max(0.0, block_y - content_y);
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
        if (child->type != html::NodeType::Element) continue;
        cursor_y += layout_node(*child, 0.0, cursor_y, result.viewport_width,
                                style_map, result);
    }
    result.document_height = cursor_y;
    return result;
}

} // namespace browserdirector::layout
