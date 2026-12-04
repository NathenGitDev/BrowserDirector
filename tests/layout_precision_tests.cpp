#include "browserdirector/css/parser.hpp"
#include "browserdirector/css/style.hpp"
#include "browserdirector/html/parser.hpp"
#include "browserdirector/layout/layout.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

int main() {
    using namespace browserdirector;
    html::Parser html_parser;
    const auto document = html_parser.parse(
        "<div id='outer' style='font-size:20px;width:10em;padding:1em'>"
        "<span id='inner' style='font-size:150%'>relative text</span></div>"
        "<div id='physical' style='width:1in;padding:6pt;margin:0'>physical</div>");

    css::StyleEngine style_engine;
    const auto styles = style_engine.compute(*document, {});
    const html::Node* outer = nullptr;
    const html::Node* inner = nullptr;
    const html::Node* physical = nullptr;
    for (const auto& item : styles) {
        if (item.node->attribute("id") == "outer") outer = item.node;
        if (item.node->attribute("id") == "inner") inner = item.node;
        if (item.node->attribute("id") == "physical") physical = item.node;
    }
    assert(outer && inner && physical);

    bool resolved_relative_font = false;
    for (const auto& item : styles) {
        if (item.node == inner) {
            resolved_relative_font = true;
            assert(item.properties.at("font-size") == "30.000000px");
        }
    }
    assert(resolved_relative_font);

    const auto layout = layout::LayoutEngine{}.layout(*document, styles, 500.0);
    bool checked_em_box = false;
    bool checked_physical_box = false;
    for (const auto& box : layout.boxes) {
        if (box.node == outer) {
            checked_em_box = true;
            assert(box.content.width == 200.0);
            assert(box.padding.left == 20.0 && box.padding.right == 20.0);
            assert(box.border_box.width == 240.0);
        }
        if (box.node == physical) {
            checked_physical_box = true;
            assert(box.content.width == 96.0);
            assert(std::abs(box.padding.left - 8.0) < 0.0001);
            assert(std::abs(box.border_box.width - 112.0) < 0.0001);
        }
    }
    assert(checked_em_box && checked_physical_box);

    std::cout << "BrowserDirector layout precision tests passed\n";
}
