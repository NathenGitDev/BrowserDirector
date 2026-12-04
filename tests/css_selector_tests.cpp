#include "browserdirector/css/selector.hpp"
#include "browserdirector/html/parser.hpp"

#include <cassert>
#include <iostream>

int main() {
    using namespace browserdirector;
    html::Parser parser;
    const auto document = parser.parse(
        "<div class='card' data-tags='alpha beta' data-kind='prefixed-value'>"
        "<span class='first'></span><span class='second'></span>"
        "<p data-word='Hello World'></p></div><section id='main'><i></i></section>");

    const auto* card = document->first_element("div");
    const auto* first = document->first_element("span");
    const auto* paragraph = document->first_element("p");
    const auto* section = document->first_element("section");
    assert(card && first && paragraph && section);

    assert(css::matches_selector(*card, ".card, #main"));
    assert(css::matches_selector(*card, "[data-tags~='beta']"));
    assert(css::matches_selector(*card, "[data-kind|='prefixed']"));
    assert(css::matches_selector(*paragraph, "[data-word*='world' i]"));
    assert(css::matches_selector(*first, "div > span:first-child"));
    assert(css::matches_selector(*document->first_element("span")->parent->children[1],
        "span:last-child") == false);
    assert(css::matches_selector(*section, "section:only-child") == false);
    assert(css::matches_selector(*section->children.front(), "i:only-child"));
    assert(css::matches_selector(*first, "span:empty"));
    assert(css::matches_selector(*first->parent->children[1], "span:nth-child(2)"));

    const auto grouped = css::selector_specificity(".card, #main");
    assert(grouped.ids == 1 && grouped.classes == 0);
    const auto matched = css::matching_selector_specificity(*card, ".card, #main");
    assert(matched.ids == 0 && matched.classes == 1);

    std::cout << "BrowserDirector CSS selector tests passed\n";
}
