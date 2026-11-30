#pragma once

#include "browserdirector/url.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace browserdirector::network {

struct HttpHeader {
    std::string name;
    std::string value;
};

struct HttpRequest {
    Url url;
    std::string user_agent{"BrowserDirector/0.2 (early-web engine)"};
    long connect_timeout_seconds{10};
    long timeout_seconds{25};
    std::size_t maximum_body_bytes{16U * 1024U * 1024U};
    long maximum_redirects{8};
};

struct HttpResponse {
    long status_code{0};
    std::string effective_url;
    std::vector<HttpHeader> headers;
    std::string body;
    std::string error;

    [[nodiscard]] std::string header(std::string_view name) const;
    [[nodiscard]] bool successful() const noexcept;
};

class HttpClient {
public:
    [[nodiscard]] HttpResponse get(const HttpRequest& request) const;
};

} // namespace browserdirector::network
