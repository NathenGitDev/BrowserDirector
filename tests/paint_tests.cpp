#include "browserdirector/css/parser.hpp"
#include "browserdirector/css/style.hpp"
#include "browserdirector/html/parser.hpp"
#include "browserdirector/layout/layout.hpp"
#include "browserdirector/paint/paint.hpp"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

namespace {
class RecordingPainter final : public browserdirector::paint::Painter {
public:
    int fills{0};
    int texts{0};
    void fill_rect(const browserdirector::layout::Rect&, browserdirector::paint::Color) override {
        ++fills;
    }
    void draw_text(const browserdirector::layout::Rect&, const std::string&,
                   browserdirector::paint::Color, double, const std::string&, int, bool, bool) override {
        ++texts;
    }
};
}

int main() {
    using namespace browserdirector;
    html::Parser html_parser;
    auto document = html_parser.parse(
        "<div style='background-color: #eeeeee; border: 2px solid blue; color: red'>"
        "<p style='color: navy'>Paint me</p></div>");
    css::StyleEngine style_engine;
    const auto styles = style_engine.compute(*document, {});
    layout::LayoutEngine layout_engine;
    const auto layout = layout_engine.layout(*document, styles, 320.0);

    paint::PaintEngine paint_engine;
    const auto display = paint_engine.build(layout, styles);
    assert(display.width == 320.0);
    assert(display.height == layout.document_height);
    assert(!display.commands.empty());

    bool saw_background = false;
    bool saw_text = false;
    for (const auto& command : display.commands) {
        if (command.type == paint::CommandType::FillRect &&
            command.color.red == 238 && command.color.green == 238 &&
            command.color.blue == 238) saw_background = true;
        if (command.type == paint::CommandType::DrawText &&
            command.text == "Paint" && command.color.blue == 128) saw_text = true;
    }
    assert(saw_background && saw_text);

    RecordingPainter painter;
    paint::render(display, painter);
    assert(painter.fills > 0 && painter.texts > 0);
    std::cout << "BrowserDirector paint tests passed\n";
}
