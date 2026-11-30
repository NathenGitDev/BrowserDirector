#pragma once

#include "browserdirector/network/http.hpp"

#include <string>
#include <vector>

namespace browserdirector {

struct LoadedLink {
    std::string text;
    std::string url;
};

struct LoadedPage {
    std::string requested_url;
    std::string final_url;
    std::string title;
    std::string text;
    std::string content_type;
    long status_code{0};
    std::vector<LoadedLink> links;
    std::string error;

    [[nodiscard]] bool loaded() const noexcept { return error.empty() && status_code >= 200 && status_code < 400; }
};

class ResourceLoader {
public:
    explicit ResourceLoader(network::HttpRequest request = {});
    [[nodiscard]] LoadedPage load(const std::string& address) const;
private:
    network::HttpRequest request_;
};

} // namespace browserdirector
