#include "browserdirector/engine.hpp"
#include "browserdirector/resource_loader.hpp"
#include "browserdirector/url.hpp"
#include "browserdirector/css/parser.hpp"
#include "browserdirector/css/style.hpp"
#include "browserdirector/html/parser.hpp"
#include "browserdirector/layout/layout.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {

void collect_inline_styles(const browserdirector::html::Node& node,
                           browserdirector::css::Parser& parser,
                           std::vector<browserdirector::css::StyleSheet>& sheets) {
    if (node.type == browserdirector::html::NodeType::Element && node.name == "style")
        sheets.push_back(parser.parse(node.text_content()));
    for (const auto& child : node.children) collect_inline_styles(*child, parser, sheets);
}

void print_layout(const browserdirector::layout::LayoutResult& result) {
    std::cout << "\nLayout (1024px viewport; estimated text metrics): "
              << result.document_height << "px document height\n";
    std::cout << "Text layout: " << result.lines.size() << " line boxes\n";
    std::size_t shown_lines = 0;
    for (const auto& line : result.lines) {
        if (shown_lines++ >= 8) break;
        std::string text;
        for (std::size_t i = 0; i < line.fragment_count; ++i) {
            const auto index = line.first_fragment + i;
            if (index >= result.text_fragments.size()) break;
            if (!text.empty()) text += " ";
            text += result.text_fragments[index].text;
        }
        std::cout << "  line (" << line.bounds.x << "," << line.bounds.y
                  << ") width=" << line.bounds.width << " : " << text << "\n";
    }
    std::size_t shown_boxes = 0;
    for (const auto& box : result.boxes) {
        if (shown_boxes++ >= 12) break;
        if (!box.node) continue;
        std::cout << "  " << box.node->name;
        const auto id = box.node->attribute("id");
        const auto classes = box.node->attribute("class");
        if (!id.empty()) std::cout << "#" << id;
        if (!classes.empty()) std::cout << "." << classes;
        std::cout << " content=(" << box.content.x << "," << box.content.y << ") "
                  << box.content.width << "x" << box.content.height
                  << " border-box=" << box.border_box.width << "x"
                  << box.border_box.height << "\n";
    }
}

int load_remote(const std::string& address) {
    const browserdirector::ResourceLoader loader;
    const auto page = loader.load(address);
    if (!page.error.empty()) {
        std::cerr << "Could not load page: " << page.error << '\n';
        return 1;
    }
    std::cout << (page.title.empty() ? "(untitled)" : page.title)
              << " [" << page.status_code << "]\n";
    if (!page.final_url.empty()) std::cout << page.final_url << "\n";
    std::cout << "\n" << page.text << "\n";
    std::cout << "\nStylesheets applied: " << page.stylesheet_count << "\n";
    std::size_t shown = 0;
    for (const auto& element : page.styled_elements) {
        if (element.properties.empty() || shown >= 12) continue;
        ++shown;
        std::cout << "  " << element.tag;
        if (!element.id.empty()) std::cout << "#" << element.id;
        if (!element.classes.empty()) std::cout << "." << element.classes;
        std::cout << " {";
        for (const auto& [name, value] : element.properties)
            std::cout << " " << name << ": " << value << ";";
        std::cout << " }\n";
    }
    std::cout << "\nLayout (1024px viewport; estimated text metrics): "
              << page.document_height << "px document height\n";
    std::cout << "Text layout: " << page.text_lines.size() << " line boxes\n";
    std::size_t text_lines_shown = 0;
    for (const auto& line : page.text_lines) {
        if (text_lines_shown++ >= 8) break;
        std::cout << "  line (" << line.x << "," << line.y << ") width="
                  << line.width << " : " << line.text << "\n";
    }
    std::size_t layout_shown = 0;
    for (const auto& box : page.layout_boxes) {
        if (layout_shown++ >= 12) break;
        std::cout << "  " << box.tag;
        if (!box.id.empty()) std::cout << "#" << box.id;
        if (!box.classes.empty()) std::cout << "." << box.classes;
        std::cout << " content=(" << box.content.x << "," << box.content.y << ") "
                  << box.content.width << "x" << box.content.height
                  << " border-box=" << box.border_box.width << "x"
                  << box.border_box.height << "\n";
    }
    if (!page.links.empty()) {
        std::cout << "\nLinks:\n";
        for (const auto& link : page.links)
            std::cout << " - " << link.text << " -> " << link.url << '\n';
    }
    return page.loaded() ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: browserdirector <http(s)://url | local-html-file>\n";
        return 2;
    }
    const std::string input_name = argv[1];
    const auto url = browserdirector::parse_url(input_name);
    if (url.valid()) {
        if (!url.is_http()) {
            std::cerr << "Only HTTP and HTTPS URLs are supported.\n";
            return 2;
        }
        return load_remote(input_name);
    }

    std::ifstream input(input_name, std::ios::binary);
    if (!input) {
        std::cerr << "Could not open: " << input_name << '\n';
        return 1;
    }
    const std::string html((std::istreambuf_iterator<char>(input)),
                           std::istreambuf_iterator<char>());
    const browserdirector::Engine engine;
    const auto document = engine.parse_html(html);
    std::cout << (document.title.empty() ? "(untitled)" : document.title)
              << "\n\n" << document.text << "\n";

    browserdirector::html::Parser html_parser;
    auto dom = html_parser.parse(html);
    browserdirector::css::Parser css_parser;
    std::vector<browserdirector::css::StyleSheet> sheets;
    collect_inline_styles(*dom, css_parser, sheets);
    const browserdirector::css::StyleEngine style_engine;
    const auto styled_nodes = style_engine.compute(*dom, sheets);
    const browserdirector::layout::LayoutEngine layout_engine;
    print_layout(layout_engine.layout(*dom, styled_nodes, 1024.0));

    for (const auto& link : document.links)
        std::cout << " - " << link.text << " -> " << link.href << '\n';
    return 0;
}
