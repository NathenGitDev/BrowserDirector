#include "browserdirector/css/parser.hpp"

#include <cassert>
#include <iostream>

int main() {
    using namespace browserdirector::css;
    const auto sheet = Parser{}.parse(
        "/* leading comment */\n"
        ".card, #main { color: red; content: \"a;b:c\"; "
        "background-image: url(data:image/svg+xml;utf8,<svg>{x}</svg>); "
        "font-family: 'A:B'; width: calc(100% - 2px); }\n"
        "p { margin: 0; }");

    assert(sheet.rules.size() == 2);
    assert(sheet.rules[0].selector == ".card, #main");
    assert(sheet.rules[0].declarations.size() == 5);
    assert(sheet.rules[0].declarations[0].property == "color");
    assert(sheet.rules[0].declarations[1].value == "\"a;b:c\"");
    assert(sheet.rules[0].declarations[2].value ==
        "url(data:image/svg+xml;utf8,<svg>{x}</svg>)");
    assert(sheet.rules[0].declarations[3].value == "'A:B'");
    assert(sheet.rules[0].declarations[4].value == "calc(100% - 2px)");
    assert(sheet.rules[1].declarations.size() == 1);

    const auto important = Parser{}.parse("a { color: blue !important; }");
    assert(important.rules.size() == 1);
    assert(important.rules[0].declarations[0].important);
    assert(important.rules[0].declarations[0].value == "blue");

    std::cout << "BrowserDirector CSS parser tests passed\n";
}
