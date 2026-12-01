#include "browserdirector/engine.hpp"
#include "browserdirector/resource_loader.hpp"
#include "browserdirector/url.hpp"
#include "browserdirector/css/parser.hpp"
#include "browserdirector/css/style.hpp"
#include "browserdirector/html/parser.hpp"
#include "browserdirector/js/script.hpp"
#include "browserdirector/layout/layout.hpp"
#include "browserdirector/paint/paint.hpp"
#include "browserdirector/paint/software.hpp"
#include "browserdirector/xml/parser.hpp"
#include <fstream>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

namespace {

void collect_local_stylesheets(
    const browserdirector::html::Node& node,
    browserdirector::css::Parser& parser,
    std::vector<browserdirector::css::StyleSheet>& sheets,
    const std::filesystem::path& document_directory,
    std::size_t& external_count) {
    if (node.type == browserdirector::html::NodeType::Element && node.name == "style") {
        sheets.push_back(parser.parse(node.text_content()));
    } else if (node.type == browserdirector::html::NodeType::Element && node.name == "link") {
        std::string rel = node.attribute("rel");
        std::transform(rel.begin(), rel.end(), rel.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        std::string href = node.attribute("href");
        const bool stylesheet = rel.find("stylesheet") != std::string::npos;
        const bool remote = href.rfind("http://", 0) == 0 ||
            href.rfind("https://", 0) == 0 || href.rfind("//", 0) == 0;
        if (stylesheet && !href.empty() && !remote && external_count < 16) {
            ++external_count;
            const auto suffix = href.find_first_of("?#");
            if (suffix != std::string::npos) href.resize(suffix);
            const std::filesystem::path relative_path(href);
            std::error_code error;
            const auto root = std::filesystem::weakly_canonical(document_directory, error);
            if (!error && !relative_path.is_absolute() && !relative_path.has_root_name()) {
                const auto target = std::filesystem::weakly_canonical(root / relative_path, error);
                if (!error) {
                    const auto within_root = target.lexically_relative(root);
                    const bool escapes_root = within_root.empty() ||
                        (!within_root.empty() && *within_root.begin() == "..");
                    if (!escapes_root && std::filesystem::is_regular_file(target, error) && !error) {
                        const auto size = std::filesystem::file_size(target, error);
                        if (!error && size <= 1024U * 1024U) {
                            std::ifstream css_file(target, std::ios::binary);
                            if (css_file) {
                                const std::string source((std::istreambuf_iterator<char>(css_file)),
                                    std::istreambuf_iterator<char>());
                                sheets.push_back(parser.parse(source));
                            }
                        }
                    }
                }
            }
        }
    }
    for (const auto& child : node.children)
        collect_local_stylesheets(*child, parser, sheets, document_directory, external_count);
}

void print_layout(const browserdirector::layout::LayoutResult& result) {
    std::cout << "\nLayout (" << result.viewport_width
              << "px viewport; estimated text metrics): "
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
    const bool render_mode = argc >= 2 && std::string(argv[1]) == "--render";
    if ((!render_mode && argc != 2) ||
        (render_mode && (argc < 4 || argc > 5))) {
        std::cerr << "Usage:\\n"
                  << "  browserdirector <http(s)://url | local-html-or-xml-file>\\n"
                  << "  browserdirector --render <local-html-or-xml-file> <output.bmp> [viewport-width]\\n";
        return 2;
    }
    const std::string input_name = render_mode ? argv[2] : argv[1];
    double viewport_width = 1024.0;
    if (render_mode && argc == 5) {
        char* end = nullptr;
        viewport_width = std::strtod(argv[4], &end);
        if (end == argv[4] || *end != '\\0' || !std::isfinite(viewport_width) ||
            viewport_width < 64.0 || viewport_width > 16384.0) {
            std::cerr << "Viewport width must be between 64 and 16384 pixels.\\n";
            return 2;
        }
    }
    const auto url = browserdirector::parse_url(input_name);
    if (url.valid()) {
        if (!url.is_http()) {
            std::cerr << "Only HTTP and HTTPS URLs are supported.\\n";
            return 2;
        }
        if (render_mode) {
            std::cerr << "BMP rendering currently accepts local HTML/XML files only.\\n";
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
    std::string extension = std::filesystem::path(input_name).extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    const bool xml_document = extension == ".xml" || extension == ".xhtml" ||
        extension == ".xht" || extension == ".svg" || html.rfind("<?xml", 0) == 0;

    std::unique_ptr<browserdirector::html::Node> dom;
    if (xml_document) {
        browserdirector::xml::Parser xml_parser;
        auto parsed = xml_parser.parse(html);
        if (!parsed.success) {
            std::cerr << "Could not parse XML at byte " << parsed.error_offset
                      << ": " << parsed.error << '\n';
            return 1;
        }
        dom = std::move(parsed.document);
        const auto* title_node = dom->first_element("title");
        const std::string title = title_node ? title_node->text_content() : "(untitled)";
        std::cout << title << "\n\n" << dom->text_content() << "\n";
        std::cout << "Document syntax: well-formed XML\n";
    } else {
        const browserdirector::Engine engine;
        const auto document = engine.parse_html(html);
        std::cout << (document.title.empty() ? "(untitled)" : document.title)
                  << "\n\n" << document.text << "\n";
        browserdirector::html::Parser html_parser;
        dom = html_parser.parse(html);
        std::cout << "Document syntax: tolerant HTML\n";
    }
    const auto scripts = browserdirector::js::discover_scripts(*dom);
    std::cout << "JavaScript scripts discovered: " << scripts.scripts.size()
              << " (data blocks: " << scripts.ignored_script_count
              << ", rejected by limits: " << scripts.rejected_script_count << ")\n";
    for (const auto& script : scripts.scripts) {
        std::cout << "  [" << script.document_order << "] ";
        if (script.kind == browserdirector::js::ScriptKind::ModuleUnsupported) {
            std::cout << "module (execution unsupported)";
        } else if (script.kind == browserdirector::js::ScriptKind::DataBlock) {
            std::cout << "data block";
        } else {
            std::cout << (script.external ? "external classic" : "inline classic");
            if (script.scheduling == browserdirector::js::ScriptScheduling::Async)
                std::cout << ", async";
            else if (script.scheduling == browserdirector::js::ScriptScheduling::Defer)
                std::cout << ", defer";
            else
                std::cout << ", parser-blocking";
        }
        if (script.external && !script.source_url.empty())
            std::cout << " -> " << script.source_url;
        else if (!script.external)
            std::cout << " (" << script.code.size() << " bytes)";
        std::cout << "\n";
    }
    browserdirector::css::Parser css_parser;
    std::vector<browserdirector::css::StyleSheet> sheets;
    std::size_t external_stylesheet_count = 0;
    const auto document_directory = std::filesystem::absolute(
        std::filesystem::path(input_name)).parent_path();
    collect_local_stylesheets(*dom, css_parser, sheets, document_directory,
        external_stylesheet_count);
    std::cout << "Stylesheets applied: " << sheets.size() << "\n";
    const browserdirector::css::StyleEngine style_engine;
    const auto styled_nodes = style_engine.compute(*dom, sheets);
    const browserdirector::layout::LayoutEngine layout_engine;
    const auto layout_result = layout_engine.layout(*dom, styled_nodes, viewport_width);
    print_layout(layout_result);
    const browserdirector::paint::PaintEngine paint_engine;
    const auto display_list = paint_engine.build(layout_result, styled_nodes);
    std::cout << "Paint display list: " << display_list.commands.size() << " commands\\n";
    if (render_mode) {
        const double image_height = std::max(1.0, std::ceil(display_list.height));
        if (!std::isfinite(image_height) || image_height > 16384.0) {
            std::cerr << "Document is too tall for a single BMP (maximum 16384 pixels).\\n";
            return 1;
        }
        try {
            browserdirector::paint::SoftwareSurface surface(
                static_cast<std::size_t>(std::ceil(display_list.width)),
                static_cast<std::size_t>(image_height));
            browserdirector::paint::render(display_list, surface);
            std::string error;
            if (!surface.write_bmp(argv[3], &error)) {
                std::cerr << error << '\\n';
                return 1;
            }
            std::cout << "Rendered " << surface.width() << "x" << surface.height()
                      << " pixels to " << argv[3] << "\\n";
        } catch (const std::exception& exception) {
            std::cerr << "Could not create render surface: " << exception.what() << '\\n';
            return 1;
        }
    }
    return 0;
}
