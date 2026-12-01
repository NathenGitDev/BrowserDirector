#include "browserdirector/html/parser.hpp"

#include <cassert>
#include <iostream>

int main() {
    using namespace browserdirector::html;
    Parser parser;

    auto script_doc = parser.parse(
        "<html><body><script>if (left < right) { value = '<div>'; }</script>"
        "<div id='after'>after</div></body></html>");
    const Node* script = script_doc->first_element("script");
    const Node* after = script_doc->first_element("div");
    assert(script);
    assert(script->text_content() == "if (left < right) { value = '<div>'; }");
    assert(after && after->attribute("id") == "after");
    assert(after->text_content() == "after");

    auto style_doc = parser.parse(
        "<style>.sample::before { content: '<tag>'; }</STYLE><p>visible</p>");
    const Node* style = style_doc->first_element("style");
    const Node* paragraph = style_doc->first_element("p");
    assert(style && style->text_content() == ".sample::before { content: '<tag>'; }");
    assert(paragraph && paragraph->text_content() == "visible");

    auto textarea_doc = parser.parse("<textarea>one < two &amp; three</textarea>");
    const Node* textarea = textarea_doc->first_element("textarea");
    assert(textarea && textarea->text_content() == "one < two &amp; three");

    auto malformed_doc = parser.parse("<p>first<h2>heading</h2><p>second");
    const Node* first = malformed_doc->first_element("p");
    assert(first && first->text_content() == "first");
    const Node* heading = malformed_doc->first_element("h2");
    assert(heading && heading->text_content() == "heading");

    std::cout << "BrowserDirector raw-text tests passed\n";
}
