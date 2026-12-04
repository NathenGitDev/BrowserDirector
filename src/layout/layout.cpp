#include "browserdirector/layout/layout.hpp"
#include "browserdirector/font/text.hpp"
#include "browserdirector/font/bidi.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>
#include <limits>
#include <utility>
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
    const auto text = trim(value);
    if (text.empty()) return fallback;
    char* end = nullptr;
    const double parsed = std::strtod(text.c_str(), &end);
    if (end == text.c_str() || !std::isfinite(parsed)) return fallback;
    while (*end && std::isspace(static_cast<unsigned char>(*end))) ++end;
    return *end == '\0' ? parsed : fallback;
}

double length(const std::string& value, double reference, double fallback = 0.0, double em_size = 16.0) {
    const auto text = trim(value);
    if (text.empty() || text == "auto") return fallback;
    if (text.back() == '%') {
        const double percentage = number(text.substr(0, text.size() - 1),
            std::numeric_limits<double>::quiet_NaN());
        return std::isfinite(percentage) ? reference * percentage / 100.0 : fallback;
    }
    const auto unit_value = [&](std::size_t suffix) {
        return number(text.substr(0, text.size() - suffix), fallback);
    };
    if (text.size() >= 2 && text.substr(text.size() - 2) == "px")
        return unit_value(2);
    if (text.size() >= 2 && text.substr(text.size() - 2) == "em")
        return unit_value(2) * em_size;
    if (text.size() >= 3 && text.substr(text.size() - 3) == "rem")
        return unit_value(3) * 16.0;
    if (text.size() >= 2 && text.substr(text.size() - 2) == "pt")
        return unit_value(2) * (96.0 / 72.0);
    if (text.size() >= 2 && text.substr(text.size() - 2) == "pc")
        return unit_value(2) * 16.0;
    if (text.size() >= 2 && text.substr(text.size() - 2) == "in")
        return unit_value(2) * 96.0;
    if (text.size() >= 2 && text.substr(text.size() - 2) == "cm")
        return unit_value(2) * (96.0 / 2.54);
    if (text.size() >= 2 && text.substr(text.size() - 2) == "mm")
        return unit_value(2) * (96.0 / 25.4);
    const double unitless = number(text, fallback);
    return unitless == 0.0 ? 0.0 : fallback;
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

std::vector<std::string> utf8_glyphs(const std::string& value) {
    // Keep layout deterministic when old documents contain malformed UTF-8.
    static const std::string replacement = "\xEF\xBF\xBD";
    std::vector<std::string> result;
    for (std::size_t i = 0; i < value.size();) {
        const auto lead = static_cast<unsigned char>(value[i]);
        std::size_t count = 1;
        if (lead >= 0xC2 && lead <= 0xDF) count = 2;
        else if (lead >= 0xE0 && lead <= 0xEF) count = 3;
        else if (lead >= 0xF0 && lead <= 0xF4) count = 4;

        bool valid = count == 1 ? lead <= 0x7F : i + count <= value.size();
        if (valid) {
            for (std::size_t j = 1; j < count; ++j) {
                const auto continuation = static_cast<unsigned char>(value[i + j]);
                if ((continuation & 0xC0) != 0x80) { valid = false; break; }
            }
        }
        if (valid && count == 3) {
            const auto second = static_cast<unsigned char>(value[i + 1]);
            if ((lead == 0xE0 && second < 0xA0) || (lead == 0xED && second >= 0xA0))
                valid = false;
        }
        if (valid && count == 4) {
            const auto second = static_cast<unsigned char>(value[i + 1]);
            if ((lead == 0xF0 && second < 0x90) || (lead == 0xF4 && second > 0x8F))
                valid = false;
        }
        if (valid) {
            result.push_back(value.substr(i, count));
            i += count;
        } else {
            result.push_back(replacement);
            ++i;
        }
    }
    return result;
}

double font_size(const css::ComputedStyle& style);\n\nEdges edge_values(const css::ComputedStyle& style, const std::string& property, double reference) {
    Edges result;
    const auto found = style.find(property);
    if (found != style.end()) {
        const auto parts = words(found->second);
        if (!parts.empty() && parts.size() <= 4) {
            std::vector<double> values;
            for (const auto& part : parts) values.push_back(length(part, reference, 0.0, font_size(style)));
            if (values.size() == 1) result = {values[0], values[0], values[0], values[0]};
            else if (values.size() == 2) result = {values[0], values[1], values[0], values[1]};
            else if (values.size() == 3) result = {values[0], values[1], values[2], values[1]};
            else result = {values[0], values[1], values[2], values[3]};
        }
    }
    const auto top = style.find(property + "-top");
    const auto right = style.find(property + "-right");
    const auto bottom = style.find(property + "-bottom");
    const auto left = style.find(property + "-left");
    if (top != style.end()) result.top = length(top->second, reference, 0.0, font_size(style));
    if (right != style.end()) result.right = length(right->second, reference, 0.0, font_size(style));
    if (bottom != style.end()) result.bottom = length(bottom->second, reference, 0.0, font_size(style));
    if (left != style.end()) result.left = length(left->second, reference, 0.0, font_size(style));
    return result;
}

double side_value(const css::ComputedStyle& style, const std::string& property,
                  const std::string& side, double reference, double fallback) {
    const auto found = style.find(property + "-" + side);
    return found == style.end() ? fallback : length(found->second, reference, fallback, font_size(style));
}

bool margin_is_auto(const css::ComputedStyle& style, const std::string& side) {
    const auto explicit_side = style.find("margin-" + side);
    if (explicit_side != style.end()) return trim(explicit_side->second) == "auto";
    const auto shorthand = style.find("margin");
    if (shorthand == style.end()) return false;
    const auto parts = words(shorthand->second);
    if (parts.empty() || parts.size() > 4) return false;
    std::array<std::string, 4> values;
    if (parts.size() == 1) values = {parts[0], parts[0], parts[0], parts[0]};
    else if (parts.size() == 2) values = {parts[0], parts[1], parts[0], parts[1]};
    else if (parts.size() == 3) values = {parts[0], parts[1], parts[2], parts[1]};
    else values = {parts[0], parts[1], parts[2], parts[3]};
    if (side == "top") return values[0] == "auto";
    if (side == "right") return values[1] == "auto";
    if (side == "bottom") return values[2] == "auto";
    return values[3] == "auto";
}

double constrained_size(double value, const css::ComputedStyle& style,
                        const std::string& min_property, const std::string& max_property,
                        double reference, double extras, bool border_box) {
    auto resolve = [&](const std::string& property, double fallback) {
        const auto found = style.find(property);
        if (found == style.end() || found->second == "none" || found->second == "auto")
            return fallback;
        double resolved = length(found->second, reference, fallback, font_size(style));
        if (border_box && std::isfinite(resolved)) resolved = std::max(0.0, resolved - extras);
        return resolved;
    };
    double minimum = resolve(min_property, 0.0);
    double maximum = resolve(max_property, std::numeric_limits<double>::infinity());
    if (minimum > maximum) maximum = minimum;
    return std::max(minimum, std::min(value, maximum));
}

Edges border_values(const css::ComputedStyle& style, double reference) {
    auto result = edge_values(style, "border-width", reference);
    const auto shorthand = style.find("border");
    if (shorthand != style.end()) {
        for (const auto& part : words(shorthand->second)) {
            if (part.find("px") != std::string::npos ||
                (!part.empty() && std::isdigit(static_cast<unsigned char>(part[0])))) {
                const double all = length(part, reference, 0.0, font_size(style));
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
    if (found == style.end()) return 16.0;
    const double resolved = length(found->second, 16.0,
        std::numeric_limits<double>::quiet_NaN());
    return std::isfinite(resolved) && resolved >= 0.0 ? resolved : 16.0;
}

std::string font_family(const css::ComputedStyle& style) {
    const auto found = style.find("font-family");
    if (found == style.end()) return "sans-serif";
    auto value = trim(found->second);
    const auto comma = value.find(',');
    if (comma != std::string::npos) value.resize(comma);
    if (value.size() >= 2 && ((value.front() == '"' && value.back() == '"' ) || (value.front() == 39 && value.back() == 39)))
        value = value.substr(1, value.size() - 2);
    return value.empty() ? "sans-serif" : value;
}

int font_weight(const css::ComputedStyle& style) {
    const auto found = style.find("font-weight");
    if (found == style.end()) return 400;
    if (found->second == "bold" || found->second == "bolder") return 700;
    return static_cast<int>(std::clamp(number(found->second, 400), 100.0, 900.0));
}

bool font_italic(const css::ComputedStyle& style) {
    const auto found = style.find("font-style");
    return found != style.end() && (found->second == "italic" || found->second == "oblique");
}

double shaped_width(const std::string& text, const css::ComputedStyle& style, double size, bool right_to_left = false) {
    if (size <= 0.0) return 0.0;
    return font::TextShaper::shape(text, size, font_family(style),
                                   font_weight(style), font_italic(style), right_to_left).advance;
}

double line_height(const css::ComputedStyle& style, double size) {
    const auto found = style.find("line-height");
    if (size <= 0.0) return 0.0;
    if (found == style.end() || trim(found->second) == "normal")
        return font::TextShaper::shape("Hg", size, font_family(style),
            font_weight(style), font_italic(style)).line_height;
    const auto value = trim(found->second);
    double resolved = std::numeric_limits<double>::quiet_NaN();
    if (value.size() >= 2 && value.substr(value.size() - 2) == "px")
        resolved = length(value, size, std::numeric_limits<double>::quiet_NaN(), size);
    else if (!value.empty() && value.back() == '%')
        resolved = length(value, size, std::numeric_limits<double>::quiet_NaN());
    else {
        const double multiplier = number(value, std::numeric_limits<double>::quiet_NaN());
        if (std::isfinite(multiplier)) resolved = multiplier * size;
    }
    return std::isfinite(resolved) && resolved >= 0.0 ? resolved :
        font::TextShaper::shape("Hg", size, font_family(style), font_weight(style), font_italic(style)).line_height;
}

struct LineBuilder {
    LayoutResult& result;
    double origin_x;
    double y;
    double max_width;
    double cursor_x;
    double height{0.0};
    std::size_t first_fragment;
    std::string text_align;
    font::BaseDirection base_direction{font::BaseDirection::LeftToRight};
    const StyleMap& styles;
    bool has_content{false};
    bool pending_space{false};

    LineBuilder(LayoutResult& output, double x, double top, double width,
                std::string alignment, font::BaseDirection direction, const StyleMap& style_map)
        : result(output), origin_x(x), y(top), max_width(std::max(0.0, width)),
          cursor_x(x), first_fragment(output.text_fragments.size()),
          text_align(std::move(alignment)), base_direction(direction), styles(style_map) {}

    void reset(double top) {
        y = top;
        cursor_x = origin_x;
        height = 0.0;
        first_fragment = result.text_fragments.size();
        has_content = false;
        pending_space = false;
    }

    void flush(bool force = false) {
        if (!has_content && !force) return;
        const std::size_t end_fragment = result.text_fragments.size();
        const std::size_t fragment_count = end_fragment - first_fragment;
        const double original_line_width = std::max(0.0, cursor_x - origin_x);
        double offset = 0.0;
        if (text_align == "center") offset = std::max(0.0, max_width - original_line_width) / 2.0;
        else if (text_align == "right") offset = std::max(0.0, max_width - original_line_width);

        struct Segment {
            std::size_t item{0};
            std::uint8_t level{0};
            std::string text;
            bool gap{false};
        };
        std::string paragraph;
        std::vector<std::size_t> item_for_codepoint;
        std::vector<double> gap_widths(fragment_count > 0 ? fragment_count - 1 : 0, 0.0);
        for (std::size_t i = 0; i < fragment_count; ++i) {
            const auto& fragment = result.text_fragments[first_fragment + i];
            for (const auto& cp : utf8_glyphs(fragment.text)) {
                paragraph += cp;
                item_for_codepoint.push_back(i);
            }
            if (i + 1 < fragment_count) {
                const auto& next = result.text_fragments[first_fragment + i + 1];
                gap_widths[i] = std::max(0.0,
                    next.bounds.x - (fragment.bounds.x + fragment.bounds.width));
                if (gap_widths[i] > 0.01) {
                    paragraph += " ";
                    item_for_codepoint.push_back(fragment_count + i);
                }
            }
        }

        std::vector<TextFragment> visual_fragments;
        double visual_x = origin_x;
        if (!paragraph.empty()) {
            const auto bidi = font::BidiResolver::resolve(paragraph, base_direction);
            std::vector<Segment> segments;
            const auto codepoints = utf8_glyphs(paragraph);
            std::vector<std::size_t> segment_for_codepoint(item_for_codepoint.size(), 0);
            for (std::size_t i = 0; i < item_for_codepoint.size(); ++i) {
                const auto item = item_for_codepoint[i];
                const auto level = static_cast<std::uint8_t>(i < bidi.embedding_levels.size() ? bidi.embedding_levels[i] : 0);
                const bool gap = item >= fragment_count;
                // Decode once, then preserve each logical codepoint in its run.
                const std::string& cp_text = codepoints[i];
                if (!segments.empty() && segments.back().item == item &&
                    segments.back().level == level && segments.back().gap == gap) {
                    segments.back().text += cp_text;
                    segment_for_codepoint[i] = segments.size() - 1;
                } else {
                    segments.push_back({item, level, cp_text, gap});
                    segment_for_codepoint[i] = segments.size() - 1;
                }
            }

            std::vector<bool> emitted(segments.size(), false);
            std::vector<std::size_t> visual_order;
            for (const auto logical_index : bidi.visual_to_logical) {
                if (logical_index >= segment_for_codepoint.size()) continue;
                const auto segment_index = segment_for_codepoint[logical_index];
                if (!emitted[segment_index]) {
                    emitted[segment_index] = true;
                    visual_order.push_back(segment_index);
                }
            }

            for (const auto segment_index : visual_order) {
                const auto& segment = segments[segment_index];
                if (segment.gap) {
                    const auto gap_index = segment.item - fragment_count;
                    if (gap_index < gap_widths.size()) visual_x += gap_widths[gap_index];
                    continue;
                }
                const auto& original = result.text_fragments[first_fragment + segment.item];
                if (original.bidi_control) continue;
                const auto& style = style_for(*original.text_node, styles);
                const double size = font_size(style);
                const bool right_to_left = (segment.level & 1U) != 0;
                const double width = shaped_width(segment.text, style, size, right_to_left);
                const double fragment_height = line_height(style, size);
                visual_fragments.push_back({original.text_node, segment.text,
                    {visual_x, y, width, fragment_height}, false, right_to_left});
                visual_x += width;
            }
        } else {
            for (std::size_t i = first_fragment; i < end_fragment; ++i)
                if (!result.text_fragments[i].bidi_control)
                    visual_fragments.push_back(result.text_fragments[i]);
        }

        result.text_fragments.erase(result.text_fragments.begin() +
            static_cast<std::ptrdiff_t>(first_fragment), result.text_fragments.end());
        for (auto& fragment : visual_fragments) {
            fragment.bounds.x += offset;
            result.text_fragments.push_back(std::move(fragment));
        }
        const std::size_t final_end = result.text_fragments.size();
        result.lines.push_back({{origin_x + offset, y, original_line_width, std::max(1.0, height)},
            first_fragment, final_end - first_fragment});
        y += std::max(1.0, height);
        cursor_x = origin_x;
        height = 0.0;
        first_fragment = result.text_fragments.size();
        has_content = false;
        pending_space = false;
    }

    void add_bidi_control(const html::Node& node, const std::string& control) {
        // Whitespace preceding an isolate belongs outside its opening control;
        // trailing whitespace belongs inside until the closing control.
        if (pending_space && has_content) {
            for (std::size_t i = result.text_fragments.size(); i > first_fragment; --i) {
                const auto& previous = result.text_fragments[i - 1];
                if (previous.bidi_control || !previous.text_node) continue;
                const auto& previous_style = style_for(*previous.text_node, styles);
                cursor_x += shaped_width(" ", previous_style, font_size(previous_style));
                break;
            }
            pending_space = false;
        }
        result.text_fragments.push_back({&node, control, {cursor_x, y, 0.0, 0.0}, true});
        has_content = true;
    }

    void add_word(const html::Node& text_node, const std::string& word,
                  const css::ComputedStyle& style, bool allow_wrap = true) {
        if (word.empty()) return;
        const double size = font_size(style);
        const double glyph_height = line_height(style, size);
        const double word_width = shaped_width(word, style, size);
        const double gap_width = shaped_width(" ", style, size);
        if (allow_wrap && has_content && pending_space &&
            cursor_x + gap_width + word_width > origin_x + max_width)
            flush();
        if (has_content && pending_space) cursor_x += gap_width;
        pending_space = false;

        // Keep the shaped word intact: splitting it by codepoint would break
        // ligatures, combining sequences, and HarfBuzz's glyph positioning.
        result.text_fragments.push_back({&text_node, word,
            {cursor_x, y, word_width, glyph_height}});
        cursor_x += word_width;
        height = std::max(height, glyph_height);
        has_content = true;
    }

    void add_preserved_text(const html::Node& node, const std::string& text,
                            const css::ComputedStyle& style, bool allow_wrap) {
        (void)allow_wrap;
        const double size = font_size(style);
        const double glyph_height = line_height(style, size);
        std::string run;
        auto emit = [&]() {
            if (run.empty()) return;
            const double width = shaped_width(run, style, size);
            result.text_fragments.push_back({&node, run, {cursor_x, y, width, glyph_height}});
            cursor_x += width;
            height = std::max(height, glyph_height);
            has_content = true;
            run.clear();
        };
        bool ended_with_newline = false;
        for (const auto& codepoint : utf8_glyphs(text)) {
            if (codepoint == "\r") continue;
            if (codepoint == "\n") {
                emit();
                pending_space = false;
                flush(true);
                ended_with_newline = true;
                continue;
            }
            ended_with_newline = false;
            run += codepoint == "\t" ? "    " : codepoint;
        }
        emit();
        if (ended_with_newline) flush(true);
        pending_space = false;
    }

    void add_text(const html::Node& node, const css::ComputedStyle& style) {
        const auto white_space_it = style.find("white-space");
        const std::string white_space = white_space_it == style.end()
            ? "normal" : white_space_it->second;
        if (white_space == "pre" || white_space == "pre-wrap") {
            add_preserved_text(node, node.data, style, white_space == "pre-wrap");
            return;
        }
        if (white_space == "pre-line") {
            std::string word;
            bool ended_with_newline = false;
            for (std::size_t i = 0; i < node.data.size(); ++i) {
                const unsigned char ch = static_cast<unsigned char>(node.data[i]);
                if (ch == '\r' || ch == '\n') {
                    if (!word.empty()) {
                        add_word(node, word, style);
                        word.clear();
                    }
                    pending_space = false;
                    flush(true);
                    ended_with_newline = true;
                    if (ch == '\r' && i + 1 < node.data.size() && node.data[i + 1] == '\n') ++i;
                } else if (std::isspace(ch)) {
                    if (!word.empty()) {
                        add_word(node, word, style);
                        word.clear();
                    }
                    if (has_content) pending_space = true;
                } else {
                    word += static_cast<char>(ch);
                    ended_with_newline = false;
                }
            }
            if (!word.empty()) add_word(node, word, style);
            if (ended_with_newline) flush(true);
            return;
        }
        const bool allow_wrap = white_space != "nowrap";
        std::string word;
        for (unsigned char ch : node.data) {
            if (std::isspace(ch)) {
                if (!word.empty()) {
                    add_word(node, word, style, allow_wrap);
                    word.clear();
                }
                if (has_content) pending_space = true;
            } else {
                word += static_cast<char>(ch);
            }
        }
        if (!word.empty()) add_word(node, word, style, allow_wrap);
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
    const auto direction = style.find("direction");
    const bool rtl = direction != style.end() && direction->second == "rtl";
    const auto ub = style.find("unicode-bidi");
    const std::string mode = ub == style.end() ? "normal" : ub->second;
    std::string open_control, close_control;
    if (mode == "embed" || mode == "bidi-override") {
        open_control = mode == "embed" ? (rtl ? "\xE2\x80\xAB" : "\xE2\x80\xAA")
                                       : (rtl ? "\xE2\x80\xAE" : "\xE2\x80\xAD");
        close_control = "\xE2\x80\xAC"; // PDF
    } else if (mode == "isolate" || mode == "isolate-override") {
        open_control = rtl ? "\xE2\x81\xA7" : "\xE2\x81\xA6"; // RLI/LRI
        if (mode == "isolate-override")
            open_control += rtl ? "\xE2\x80\xAE" : "\xE2\x80\xAD";
        close_control = mode == "isolate-override"
            ? "\xE2\x80\xAC\xE2\x81\xA9" : "\xE2\x81\xA9";
    } else if (mode == "plaintext") {
        open_control = "\xE2\x81\xA8"; // FSI
        close_control = "\xE2\x81\xA9"; // PDI
    }
    if (!open_control.empty()) line.add_bidi_control(node, open_control);
    for (const auto& child : node.children) append_inline(*child, style, styles, line);
    if (!close_control.empty()) line.add_bidi_control(node, close_control);
}

double layout_node(const html::Node& node, double x, double y, double available_width,
                   const StyleMap& styles, LayoutResult& result) {
    if (node.type != html::NodeType::Element || hidden_element(node)) return 0.0;
    const auto& style = style_for(node, styles);
    const auto display = style.find("display");
    if (display != style.end() && display->second == "none") return 0.0;

    auto margin = edge_values(style, "margin", available_width);
    const auto padding = edge_values(style, "padding", available_width);
    const auto border = border_values(style, available_width);
    const auto width_it = style.find("width");
    const bool auto_width = width_it == style.end() || trim(width_it->second) == "auto";
    const auto sizing = style.find("box-sizing");
    const bool border_box_sizing = sizing != style.end() && sizing->second == "border-box";
    const double horizontal_box_extras = padding.left + padding.right + border.left + border.right;
    double content_width = auto_width
        ? std::max(0.0, available_width - margin.left - margin.right - horizontal_box_extras)
        : std::max(0.0, length(width_it->second, available_width, 0.0, font_size(style)));
    if (!auto_width && border_box_sizing)
        content_width = std::max(0.0, content_width - horizontal_box_extras);
    const double unconstrained_width = content_width;
    content_width = constrained_size(content_width, style, "min-width", "max-width",
        available_width, horizontal_box_extras, border_box_sizing);
    content_width = std::max(0.0, content_width);

    const bool auto_left = margin_is_auto(style, "left");
    const bool auto_right = margin_is_auto(style, "right");
    const bool width_was_constrained = std::abs(content_width - unconstrained_width) > 0.0001;
    if ((!auto_width || width_was_constrained) && (auto_left || auto_right)) {
        const double remaining = available_width - content_width - horizontal_box_extras -
            (auto_left ? 0.0 : margin.left) - (auto_right ? 0.0 : margin.right);
        if (auto_left && auto_right) {
            if (remaining >= 0.0) margin.left = margin.right = remaining / 2.0;
            else { margin.left = 0.0; margin.right = remaining; }
        } else if (auto_left) margin.left = remaining;
        else margin.right = remaining;
    }

    const double content_x = x + margin.left + border.left + padding.left;
    const double content_y = y + margin.top + border.top + padding.top;
    double content_height = 0.0;

    if (!is_block(node, style)) {
        const auto align = style.find("text-align");
        const auto direction = style.find("direction");
        const auto base_direction = direction != style.end() && direction->second == "rtl"
            ? font::BaseDirection::RightToLeft : font::BaseDirection::LeftToRight;
        const std::string default_align = base_direction == font::BaseDirection::RightToLeft
            ? "right" : "left";
        LineBuilder inline_line(result, content_x, content_y, content_width,
            align == style.end() ? default_align : align->second, base_direction, styles);
        for (const auto& child : node.children) append_inline(*child, style, styles, inline_line);
        inline_line.flush();
        content_height = inline_line.y - content_y;
    } else {
        double block_y = content_y;
        double previous_bottom_margin = 0.0;
        bool previous_was_block = false;
        const auto align = style.find("text-align");
        const auto direction = style.find("direction");
        const auto base_direction = direction != style.end() && direction->second == "rtl"
            ? font::BaseDirection::RightToLeft : font::BaseDirection::LeftToRight;
        const std::string default_align = base_direction == font::BaseDirection::RightToLeft
            ? "right" : "left";
        LineBuilder line(result, content_x, block_y, content_width,
            align == style.end() ? default_align : align->second, base_direction, styles);
        for (const auto& child : node.children) {
            if (child->type == html::NodeType::Element && !hidden_element(*child) &&
                is_block(*child, style_for(*child, styles))) {
                line.flush();
                block_y = line.y;
                const auto& child_style = style_for(*child, styles);
                const auto child_margin = edge_values(child_style, "margin", content_width);
                if (previous_was_block) {
                    const double next_top = child_margin.top;
                    double collapsed = previous_bottom_margin + next_top;
                    if (previous_bottom_margin >= 0.0 && next_top >= 0.0)
                        collapsed = std::max(previous_bottom_margin, next_top);
                    else if (previous_bottom_margin <= 0.0 && next_top <= 0.0)
                        collapsed = std::min(previous_bottom_margin, next_top);
                    block_y -= previous_bottom_margin + next_top - collapsed;
                }
                block_y += layout_node(*child, content_x, block_y, content_width, styles, result);
                previous_bottom_margin = child_margin.bottom;
                previous_was_block = true;
                line.reset(block_y);
            } else {
                append_inline(*child, style, styles, line);
                if (line.has_content) previous_was_block = false;
            }
        }
        line.flush();
        content_height = line.y - content_y;
    }

    const auto height_it = style.find("height");
    if (height_it != style.end() && trim(height_it->second) != "auto" &&
        height_it->second.find('%') == std::string::npos) {
        double specified_height = length(height_it->second, 0.0, content_height, font_size(style));
        if (border_box_sizing)
            specified_height = std::max(0.0, specified_height - padding.top - padding.bottom -
                border.top - border.bottom);
        content_height = std::max(0.0, specified_height);
    }
    const double vertical_box_extras = padding.top + padding.bottom + border.top + border.bottom;
    content_height = constrained_size(content_height, style, "min-height", "max-height",
        0.0, vertical_box_extras, border_box_sizing);
    content_height = std::max(0.0, content_height);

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
    result.document_height = std::max(0.0, cursor_y);
    return result;
}

} // namespace browserdirector::layout
