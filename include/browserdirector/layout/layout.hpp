#pragma once

#include "browserdirector/css/style.hpp"
#include "browserdirector/html/dom.hpp"

#include <vector>

namespace browserdirector::layout {

struct Rect {
    double x{0};
    double y{0};
    double width{0};
    double height{0};
};

struct Edges {
    double top{0};
    double right{0};
    double bottom{0};
    double left{0};
};

struct LayoutBox {
    const html::Node* node{nullptr};
    Rect content;
    Edges margin;
    Edges border;
    Edges padding;
    Rect border_box;
};

struct LayoutResult {
    double viewport_width{0};
    double document_height{0};
    std::vector<LayoutBox> boxes;
};

class LayoutEngine {
public:
    // Computes a simplified CSS block/inline flow layout in CSS pixels.
    // Text metrics are estimates; this is not a font shaper or painter.
    [[nodiscard]] LayoutResult layout(
        const html::Node& document,
        const std::vector<css::StyledNode>& styles,
        double viewport_width) const;
};

} // namespace browserdirector::layout
