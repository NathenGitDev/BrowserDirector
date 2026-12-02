#include "browserdirector/layout/layout.hpp"

#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

int main() {
    using namespace browserdirector;

    html::Node document;
    document.type = html::NodeType::Document;

    auto paragraph = std::make_unique<html::Node>();
    paragraph->type = html::NodeType::Element;
    paragraph->name = "p";
    paragraph->parent = &document;

    auto text = std::make_unique<html::Node>();
    text->type = html::NodeType::Text;
    text->data = "\xD7\x90\xD7\x91 abc 123";
    text->parent = paragraph.get();
    paragraph->children.push_back(std::move(text));
    const auto* paragraph_node = paragraph.get();
    document.children.push_back(std::move(paragraph));

    css::StyledNode styled;
    styled.node = paragraph_node;
    styled.properties = {{"display", "block"}, {"direction", "rtl"}};

    const auto result = layout::LayoutEngine{}.layout(document, {styled}, 480.0);
    assert(result.text_fragments.size() == 3);

    std::vector<const layout::TextFragment*> visual;
    for (const auto& fragment : result.text_fragments) visual.push_back(&fragment);
    std::sort(visual.begin(), visual.end(), [](const auto* left, const auto* right) {
        return left->bounds.x < right->bounds.x;
    });

    // In an RTL paragraph the trailing Latin/numeric runs appear at the
    // visual left, while HarfBuzz retains the internal shaping of each word.
    assert(visual[0]->text == "123");
    assert(visual[1]->text == "abc");
    assert(visual[2]->text == "\xD7\x90\xD7\x91");
    assert(visual[0]->bounds.x < visual[1]->bounds.x);
    assert(visual[1]->bounds.x < visual[2]->bounds.x);

    std::cout << "BrowserDirector paragraph bidi layout tests passed\n";
}
