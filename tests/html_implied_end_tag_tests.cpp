#include "browserdirector/html/parser.hpp"

#include <cassert>
#include <iostream>

int main() {
    using namespace browserdirector::html;
    Parser parser;

    const auto paragraphs = parser.parse("<p>first<div>second</div>");
    const auto* paragraph = paragraphs->first_element("p");
    const auto* div = paragraphs->first_element("div");
    assert(paragraph && div);
    assert(paragraph->parent == paragraphs.get());
    assert(div->parent == paragraphs.get());
    assert(paragraph->text_content() == "first");

    const auto list = parser.parse("<ul><li>one<li>two</ul>");
    const auto* ul = list->first_element("ul");
    assert(ul && ul->children.size() == 2);
    assert(ul->children[0]->name == "li");
    assert(ul->children[1]->name == "li");
    assert(ul->children[0]->text_content() == "one");
    assert(ul->children[1]->text_content() == "two");

    const auto headings = parser.parse("<h2>first<h3>second");
    const auto* h2 = headings->first_element("h2");
    const auto* h3 = headings->first_element("h3");
    assert(h2 && h3 && h2->parent == headings.get() && h3->parent == headings.get());

    std::cout << "BrowserDirector HTML implied end-tag tests passed\n";
}
