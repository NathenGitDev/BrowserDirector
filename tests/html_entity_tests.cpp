#include "browserdirector/html/parser.hpp"

#include <cassert>
#include <iostream>

int main() {
    using namespace browserdirector::html;
    Parser parser;

    auto doc = parser.parse(
        "<p title='Tom &amp; Jerry' data-symbol='&#xA9;'>"
        "Tom &amp; Jerry &lt;3 &#169; &#x1F600; &unknown;"
        "</p><textarea>A &lt; B &amp; C</textarea>"
        "<title>Rock &amp; Roll</title>"
        "<script>if (a &lt; b) value = '&amp;';</script>");

    const Node* paragraph = doc->first_element("p");
    assert(paragraph);
    assert(paragraph->attribute("title") == "Tom & Jerry");
    assert(paragraph->attribute("data-symbol") == "\xC2\xA9");
    assert(paragraph->text_content() ==
        "Tom & Jerry <3 \xC2\xA9 \xF0\x9F\x98\x80 &unknown;");

    const Node* textarea = doc->first_element("textarea");
    assert(textarea && textarea->text_content() == "A < B & C");
    const Node* title = doc->first_element("title");
    assert(title && title->text_content() == "Rock & Roll");

    const Node* script = doc->first_element("script");
    assert(script && script->text_content() == "if (a &lt; b) value = '&amp;';");

    auto invalid = parser.parse("<p>&#0; &#x110000; &#xD800; &#999999999999999999999999;</p>");
    const Node* invalid_p = invalid->first_element("p");
    assert(invalid_p);
    assert(invalid_p->text_content() == "\xEF\xBF\xBD \xEF\xBF\xBD \xEF\xBF\xBD \xEF\xBF\xBD");

    auto malformed = parser.parse("<p>&#; &#x; &amp &bogus;</p>");
    const Node* malformed_p = malformed->first_element("p");
    assert(malformed_p && malformed_p->text_content() == "&#; &#x; &amp &bogus;");

    std::cout << "BrowserDirector HTML entity tests passed\n";
}
