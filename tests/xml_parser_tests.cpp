#include "browserdirector/xml/parser.hpp"

#include <cassert>
#include <iostream>

int main() {
    using browserdirector::html::NodeType;
    browserdirector::xml::Parser parser;

    const auto parsed = parser.parse(
        "<?xml version='1.0'?><site xmlns='urn:retro' id='root'>"
        "<title>Rock &amp; Roll</title><item value='&#x41;'/><!-- note -->"
        "<data><![CDATA[<raw>&text]]></data></site>");
    assert(parsed.success && parsed.document);
    const auto* site = parsed.document->first_element("site");
    assert(site && site->attribute("id") == "root");
    assert(site->attribute("xmlns") == "urn:retro");
    const auto* title = parsed.document->first_element("title");
    assert(title && title->text_content() == "Rock & Roll");
    const auto* item = parsed.document->first_element("item");
    assert(item && item->attribute("value") == "A");
    const auto* data = parsed.document->first_element("data");
    assert(data && data->text_content() == "<raw>&text");

    const auto malformed = parser.parse("<root><child></root>");
    assert(!malformed.success && !malformed.error.empty());
    const auto unknown_entity = parser.parse("<root>&external;</root>");
    assert(!unknown_entity.success);
    const auto duplicate_attribute = parser.parse("<root a='1' a='2'/>");
    assert(!duplicate_attribute.success);
    const auto doctype = parser.parse("<!DOCTYPE root [<!ENTITY x 'y'>]><root/>");
    assert(!doctype.success);
    const auto two_roots = parser.parse("<one/><two/>");
    assert(!two_roots.success);
    const auto html_style = parser.parse("<br>");
    assert(!html_style.success);

    std::cout << "BrowserDirector XML parser tests passed\n";
}
