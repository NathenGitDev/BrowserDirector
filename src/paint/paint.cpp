#include "browserdirector/paint/paint.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <unordered_map>

namespace browserdirector::paint {
namespace {

using StyleMap = std::unordered_map<const html::Node*, css::ComputedStyle>;

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

unsigned char hex_byte(char high, char low) {
    auto digit = [](char ch) -> int {
        if (ch >= '0' && ch <= '9') return ch - '0';
        if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
        if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
        return -1;
    };
    const int a = digit(high), b = digit(low);
    return a < 0 || b < 0 ? 0 : static_cast<unsigned char>(a * 16 + b);
}

Color parse_color(std::string value, Color fallback) {
    value = lower(std::move(value));
    if (value.empty() || value == "transparent") return {0, 0, 0, 0};
    if (value == "black") return {0, 0, 0, 255};
    if (value == "white") return {255, 255, 255, 255};
    if (value == "red") return {255, 0, 0, 255};
    if (value == "green") return {0, 128, 0, 255};
    if (value == "blue") return {0, 0, 255, 255};
    if (value == "navy") return {0, 0, 128, 255};
    if (value == "gray" || value == "grey") return {128, 128, 128, 255};
    if (value == "silver") return {192, 192, 192, 255};
    if (value == "yellow") return {255, 255, 0, 255};
    if (value == "purple") return {128, 0, 128, 255};
    if (value == "maroon") return {128, 0, 0, 255};
    if (value == "teal") return {0, 128, 128, 255};
    if (value == "fuchsia") return {255, 0, 255, 255};
    if (value == "aqua") return {0, 255, 255, 255};
    if (value.size() == 4 && value[0] == '#') {
        return {static_cast<unsigned char>(hex_byte(value[1], value[1])),
                static_cast<unsigned char>(hex_byte(value[2], value[2])),
                static_cast<unsigned char>(hex_byte(value[3], value[3])), 255};
    }
    if (value.size() == 7 && value[0] == '#')
        return {hex_byte(value[1], value[2]), hex_byte(value[3], value[4]),
                hex_byte(value[5], value[6]), 255};
    return fallback;
}

const css::ComputedStyle& style_for(const html::Node* node, const StyleMap& styles) {
    static const css::ComputedStyle empty;
    for (auto* current = node; current; current = current->parent) {
        const auto found = styles.find(current);
        if (found != styles.end()) return found->second;
    }
    return empty;
}

std::string property(const css::ComputedStyle& style, const std::string& key,
                     const std::string& fallback) {
    const auto found = style.find(key);
    return found == style.end() ? fallback : found->second;
}

void add_fill(DisplayList& list, const layout::Rect& rect, Color color) {
    if (rect.width <= 0.0 || rect.height <= 0.0 || color.alpha == 0) return;
    list.commands.push_back({CommandType::FillRect, rect, color, {}, 16.0});
}

void add_border(DisplayList& list, const layout::LayoutBox& box, Color color) {
    const auto& r = box.border_box;
    const auto& b = box.border;
    add_fill(list, {r.x, r.y, r.width, b.top}, color);
    add_fill(list, {r.x, r.y + r.height - b.bottom, r.width, b.bottom}, color);
    add_fill(list, {r.x, r.y + b.top, b.left, std::max(0.0, r.height - b.top - b.bottom)}, color);
    add_fill(list, {r.x + r.width - b.right, r.y + b.top, b.right,
        std::max(0.0, r.height - b.top - b.bottom)}, color);
}

} // namespace

DisplayList PaintEngine::build(const layout::LayoutResult& layout,
                               const std::vector<css::StyledNode>& styles,
                               PaintOptions options) const {
    DisplayList result;
    result.width = layout.viewport_width;
    result.height = layout.document_height;
    add_fill(result, {0.0, 0.0, result.width, result.height}, options.canvas_color);

    StyleMap style_map;
    for (const auto& item : styles) if (item.node) style_map[item.node] = item.properties;

    // Layout boxes are emitted after their descendants; reverse traversal paints
    // ancestor backgrounds first so nested backgrounds remain visible.
    for (auto it = layout.boxes.rbegin(); it != layout.boxes.rend(); ++it) {
        if (!it->node) continue;
        const auto& style = style_for(it->node, style_map);
        const auto background = parse_color(property(style, "background-color", "transparent"),
                                             {0, 0, 0, 0});
        add_fill(result, it->border_box, background);

        const auto border_color = parse_color(property(style, "border-color",
            property(style, "color", "black")), {0, 0, 0, 255});
        add_border(result, *it, border_color);
    }

    for (const auto& fragment : layout.text_fragments) {
        if (!fragment.text_node || fragment.text.empty() || fragment.bidi_control) continue;
        const auto& style = style_for(fragment.text_node, style_map);
        const auto color = parse_color(property(style, "color", "black"),
                                       {0, 0, 0, 255});
        double size = 16.0;
        const auto font = style.find("font-size");
        if (font != style.end()) {
            char* end = nullptr;
            const double parsed = std::strtod(font->second.c_str(), &end);
            if (end != font->second.c_str() && parsed >= 0.0) size = parsed;
        }
        std::string family = property(style, "font-family", "sans-serif");
        const auto comma = family.find(',');
        if (comma != std::string::npos) family.resize(comma);
        if (family.size() >= 2 && ((family.front() == '"' && family.back() == '"' ) || (family.front() == 39 && family.back() == 39)))
            family = family.substr(1, family.size() - 2);
        const std::string weight_value = property(style, "font-weight", "400");
        int weight = (weight_value == "bold" || weight_value == "bolder") ? 700 : 400;
        if (weight_value != "bold" && weight_value != "bolder") {
            char* end = nullptr;
            const long parsed = std::strtol(weight_value.c_str(), &end, 10);
            if (end != weight_value.c_str())
                weight = static_cast<int>(std::clamp(parsed, 100L, 900L));
        }
        const bool italic = (property(style, "font-style", "normal") == "italic" ||
            property(style, "font-style", "normal") == "oblique");
        result.commands.push_back({CommandType::DrawText, fragment.bounds, color,
                                   fragment.text, size, family, weight, italic, fragment.right_to_left});
    }
    return result;
}

void render(const DisplayList& display_list, Painter& painter) {
    for (const auto& command : display_list.commands) {
        if (command.type == CommandType::FillRect)
            painter.fill_rect(command.bounds, command.color);
        else
            painter.draw_text(command.bounds, command.text, command.color,
                              command.font_size, command.font_family,
                              command.font_weight, command.italic, command.right_to_left);
    }
}

} // namespace browserdirector::paint
