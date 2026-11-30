#include "browserdirector/resource_loader.hpp"

#include "browserdirector/html/parser.hpp"
#include "browserdirector/url.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

namespace browserdirector {
namespace {
void collect_text(const html::Node& node, std::string& output) {
    if (node.type == html::NodeType::Text) {
        output += node.data;
        output += ' ';
        return;
    }
    if (node.type == html::NodeType::Element &&
        (node.name == "script" || node.name == "style" || node.name == "head")) return;
    for (const auto& child : node.children) collect_text(*child, output);
}
void collect_links(const html::Node& node, const Url& base, std::vector<LoadedLink>& links) {
    if (node.type == html::NodeType::Element && node.name == "a") {
        const auto href = node.attribute("href");
        if (!href.empty()) {
            const auto target = resolve_url(base, href);
            links.push_back({node.text_content(), target.valid() ? target.serialize() : href});
        }
    }
    for (const auto& child : node.children) collect_links(*child, base, links);
}
std::string compact_whitespace(std::string value) {
    std::string result;
    bool pending = false;
    for (unsigned char c : value) {
        if (std::isspace(c)) pending = !result.empty();
        else {
            if (pending) result += ' ';
            result += static_cast<char>(c);
            pending = false;
        }
    }
    return result;
}
}
ResourceLoader::ResourceLoader(network::HttpRequest request) : request_(std::move(request)) {}
LoadedPage ResourceLoader::load(const std::string& address) const {
    LoadedPage page;
    page.requested_url = address;
    auto request = request_;
    request.url = parse_url(address);
    if (!request.url.valid() || !request.url.is_http()) {
        page.error = "Enter a valid absolute http:// or https:// URL.";
        return page;
    }
    network::HttpClient client;
    const auto response = client.get(request);
    page.status_code = response.status_code;
    page.final_url = response.effective_url;
    page.content_type = response.header("content-type");
    page.error = response.error;
    if (!page.error.empty() || response.body.empty()) {
        if (page.error.empty()) page.error = "The server returned an empty response.";
        return page;
    }
    html::Parser parser({request.maximum_body_bytes, 250000});
    auto document = parser.parse(response.body);
    if (const auto* title = document->first_element("title"))
        page.title = compact_whitespace(title->text_content());
    std::string raw_text;
    collect_text(*document, raw_text);
    page.text = compact_whitespace(std::move(raw_text));
    const auto final_base = parse_url(page.final_url.empty() ? address : page.final_url);
    collect_links(*document, final_base, page.links);
    return page;
}
} // namespace browserdirector
