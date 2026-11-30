#include "browserdirector/html/parser.hpp"
#include "browserdirector/url.hpp"
#include "browserdirector/network/http.hpp"
#include "browserdirector/resource_loader.hpp"

#include <cassert>
#include <iostream>

int main() {
    using namespace browserdirector;
    using namespace browserdirector::html;

    Parser parser;
    auto doc = parser.parse("<html><title>Old Web</title><body><p>Hello <b>world</b>"
                            "<p>Second <a href='/next'>page</a></body></html>");
    const Node* title = doc->first_element("title");
    assert(title && title->text_content() == "Old Web");
    const Node* anchor = doc->first_element("a");
    assert(anchor && anchor->attribute("href") == "/next");
    assert(anchor->text_content() == "page");

    const auto base = parse_url("http://example.com/archive/index.html");
    assert(base.valid() && base.is_http());
    assert(resolve_url(base, "../images/logo.gif").serialize() ==
           "http://example.com/images/logo.gif");
    assert(resolve_url(base, "/news").request_target() == "/news");
    browserdirector::network::HttpResponse response;
    response.headers.push_back({"Content-Type", "text/html; charset=utf-8"});
    response.status_code = 200;
    assert(response.header("content-type") == "text/html; charset=utf-8");
    assert(response.successful());

    const browserdirector::ResourceLoader loader;
    const auto invalid_page = loader.load("not-a-url");
    assert(!invalid_page.error.empty());

    std::cout << "BrowserDirector tests passed\n";
}
