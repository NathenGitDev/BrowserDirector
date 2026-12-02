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

    // Mixed-direction scripts inside one DOM text node are split into
    // independently shaped directional runs.
    html::Node mixed_document;
    mixed_document.type = html::NodeType::Document;
    auto mixed_paragraph = std::make_unique<html::Node>();
    mixed_paragraph->type = html::NodeType::Element;
    mixed_paragraph->name = "p";
    mixed_paragraph->parent = &mixed_document;
    auto mixed_text = std::make_unique<html::Node>();
    mixed_text->type = html::NodeType::Text;
    mixed_text->data = "abc\\xD7\\x90\\xD7\\x91" "123";
    mixed_text->parent = mixed_paragraph.get();
    mixed_paragraph->children.push_back(std::move(mixed_text));
    const auto* mixed_node = mixed_paragraph.get();
    mixed_document.children.push_back(std::move(mixed_paragraph));
    css::StyledNode mixed_style;
    mixed_style.node = mixed_node;
    mixed_style.properties = {{"display", "block"}, {"direction", "rtl"}};
    const auto mixed_layout = layout::LayoutEngine{}.layout(mixed_document, {mixed_style}, 480.0);
    assert(mixed_layout.text_fragments.size() >= 2);
    bool saw_latin = false, saw_hebrew = false, saw_digits = false;
    for (const auto& fragment : mixed_layout.text_fragments) {
        saw_latin = saw_latin || fragment.text.find("abc") != std::string::npos;
        saw_hebrew = saw_hebrew || fragment.text.find("\\xD7\\x90") != std::string::npos;
        saw_digits = saw_digits || fragment.text.find("123") != std::string::npos;
    }
    assert(saw_latin && saw_hebrew && saw_digits);

    // Inline unicode-bidi isolates affect paragraph resolution but are not painted.
    html::Node isolate_document;
    isolate_document.type = html::NodeType::Document;
    auto isolate_paragraph = std::make_unique<html::Node>();
    isolate_paragraph->type = html::NodeType::Element;
    isolate_paragraph->name = "p";
    isolate_paragraph->parent = &isolate_document;
    auto before = std::make_unique<html::Node>();
    before->type = html::NodeType::Text;
    before->data = "before ";
    before->parent = isolate_paragraph.get();
    auto span = std::make_unique<html::Node>();
    span->type = html::NodeType::Element;
    span->name = "span";
    span->parent = isolate_paragraph.get();
    auto isolated_text = std::make_unique<html::Node>();
    isolated_text->type = html::NodeType::Text;
    isolated_text->data = "\\xD7\\x90\\xD7\\x91";
    isolated_text->parent = span.get();
    span->children.push_back(std::move(isolated_text));
    auto after = std::make_unique<html::Node>();
    after->type = html::NodeType::Text;
    after->data = " after";
    after->parent = isolate_paragraph.get();
    isolate_paragraph->children.push_back(std::move(before));
    const auto* span_node = span.get();
    isolate_paragraph->children.push_back(std::move(span));
    isolate_paragraph->children.push_back(std::move(after));
    const auto* isolate_node = isolate_paragraph.get();
    isolate_document.children.push_back(std::move(isolate_paragraph));
    css::StyledNode isolate_parent_style;
    isolate_parent_style.node = isolate_node;
    isolate_parent_style.properties = {{"display", "block"}, {"direction", "ltr"}};
    css::StyledNode isolate_span_style;
    isolate_span_style.node = span_node;
    isolate_span_style.properties = {{"display", "inline"}, {"direction", "rtl"},
                                     {"unicode-bidi", "isolate"}};
    const auto isolate_layout = layout::LayoutEngine{}.layout(
        isolate_document, {isolate_parent_style, isolate_span_style}, 480.0);
    assert(isolate_layout.text_fragments.size() == 3);
    for (const auto& fragment : isolate_layout.text_fragments)
        assert(!fragment.bidi_control);

    std::cout << "BrowserDirector paragraph bidi layout tests passed\n";
}
