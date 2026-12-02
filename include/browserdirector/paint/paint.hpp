#pragma once

#include "browserdirector/css/style.hpp"
#include "browserdirector/layout/layout.hpp"

#include <string>
#include <vector>

namespace browserdirector::paint {

struct Color {
    unsigned char red{0};
    unsigned char green{0};
    unsigned char blue{0};
    unsigned char alpha{255};
};

enum class CommandType { FillRect, DrawText };

struct PaintCommand {
    CommandType type{CommandType::FillRect};
    layout::Rect bounds;
    Color color;
    std::string text;
    double font_size{16.0};
    std::string font_family{"sans-serif"};
    int font_weight{400};
    bool italic{false};
    bool right_to_left{false};
};

struct DisplayList {
    double width{0};
    double height{0};
    std::vector<PaintCommand> commands;
};

struct PaintOptions {
    Color canvas_color{255, 255, 255, 255};
};

class PaintEngine {
public:
    [[nodiscard]] DisplayList build(
        const layout::LayoutResult& layout,
        const std::vector<css::StyledNode>& styles,
        PaintOptions options = {}) const;
};

// A platform backend implements these primitives (for example with Win32,
// SDL, Cairo, or a future GPU renderer).
class Painter {
public:
    virtual ~Painter() = default;
    virtual void fill_rect(const layout::Rect& rect, Color color) = 0;
    virtual void draw_text(const layout::Rect& rect, const std::string& text,
                           Color color, double font_size, const std::string& font_family,
                           int font_weight, bool italic, bool right_to_left = false) = 0;
};

void render(const DisplayList& display_list, Painter& painter);

} // namespace browserdirector::paint
