#include "browserdirector/network/http.hpp"

#include <algorithm>
#include <cctype>
#include <string_view>

#ifdef BROWSERDIRECTOR_HAS_CURL
#include <curl/curl.h>
#endif

namespace browserdirector::network {
namespace {
std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}
std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}
#ifdef BROWSERDIRECTOR_HAS_CURL
struct Transfer {
    HttpResponse* response;
    std::size_t maximum;
    bool too_large{false};
};
size_t write_body(char* data, size_t size, size_t count, void* opaque) {
    auto& transfer = *static_cast<Transfer*>(opaque);
    if (size && count > static_cast<std::size_t>(-1) / size) return 0;
    const auto bytes = size * count;
    if (bytes > transfer.maximum - std::min(transfer.maximum, transfer.response->body.size())) {
        transfer.too_large = true;
        return 0;
    }
    transfer.response->body.append(data, bytes);
    return bytes;
}
size_t write_header(char* data, size_t size, size_t count, void* opaque) {
    auto& response = *static_cast<HttpResponse*>(opaque);
    if (size && count > static_cast<std::size_t>(-1) / size) return 0;
    const auto bytes = size * count;
    std::string line(data, bytes);
    if (line.rfind("HTTP/", 0) == 0) {
        response.headers.clear();
        response.body.clear();
        return bytes;
    }
    const auto colon = line.find(':');
    if (colon != std::string::npos) {
        response.headers.push_back({trim(line.substr(0, colon)), trim(line.substr(colon + 1))});
    }
    return bytes;
}
#endif
}

std::string HttpResponse::header(std::string_view name) const {
    const auto wanted = lower(std::string(name));
    for (auto it = headers.rbegin(); it != headers.rend(); ++it)
        if (lower(it->name) == wanted) return it->value;
    return {};
}
bool HttpResponse::successful() const noexcept { return status_code >= 200 && status_code < 300; }

HttpResponse HttpClient::get(const HttpRequest& request) const {
    HttpResponse response;
    if (!request.url.valid() || !request.url.is_http()) {
        response.error = "Only absolute HTTP and HTTPS URLs are supported.";
        return response;
    }
#ifndef BROWSERDIRECTOR_HAS_CURL
    response.error = "This build has no libcurl support. Install libcurl development files and reconfigure CMake.";
    return response;
#else
    // Keep one easy handle per request. Do not pool or reset handles across
    // navigations: this avoids carrying authentication or TLS trust state
    // between unrelated origins as future request features are added.
    CURL* handle = curl_easy_init();
    if (!handle) {
        response.error = "Could not initialize the HTTP transport.";
        return response;
    }
    Transfer transfer{&response, request.maximum_body_bytes};
    const std::string url = request.url.serialize();
    curl_easy_setopt(handle, CURLOPT_URL, url.c_str());
    curl_easy_setopt(handle, CURLOPT_HTTPGET, 1L);
    curl_easy_setopt(handle, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_1_1);
    curl_easy_setopt(handle, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(handle, CURLOPT_MAXREDIRS, request.maximum_redirects);
    curl_easy_setopt(handle, CURLOPT_CONNECTTIMEOUT, request.connect_timeout_seconds);
    curl_easy_setopt(handle, CURLOPT_TIMEOUT, request.timeout_seconds);
    curl_easy_setopt(handle, CURLOPT_USERAGENT, request.user_agent.c_str());
    curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, write_body);
    curl_easy_setopt(handle, CURLOPT_WRITEDATA, &transfer);
    curl_easy_setopt(handle, CURLOPT_HEADERFUNCTION, write_header);
    curl_easy_setopt(handle, CURLOPT_HEADERDATA, &response);
    curl_easy_setopt(handle, CURLOPT_NOSIGNAL, 1L);
    // BrowserDirector only fetches web documents and stylesheets. Keep both
    // initial transfers and redirects on HTTP(S); never enable file, FTP,
    // SMB, Gopher, or other libcurl protocols.
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(handle, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(handle, CURLOPT_REDIR_PROTOCOLS_STR, "http,https");
#else
    curl_easy_setopt(handle, CURLOPT_PROTOCOLS, CURLPROTO_HTTP | CURLPROTO_HTTPS);
    curl_easy_setopt(handle, CURLOPT_REDIR_PROTOCOLS, CURLPROTO_HTTP | CURLPROTO_HTTPS);
#endif
    const CURLcode result = curl_easy_perform(handle);
    if (result == CURLE_OK) {
        curl_easy_getinfo(handle, CURLINFO_RESPONSE_CODE, &response.status_code);
        char* effective = nullptr;
        curl_easy_getinfo(handle, CURLINFO_EFFECTIVE_URL, &effective);
        if (effective) response.effective_url = effective;
    } else if (transfer.too_large) {
        response.error = "Response body exceeded the configured size limit.";
    } else {
        response.error = curl_easy_strerror(result);
    }
    curl_easy_cleanup(handle);
    return response;
#endif
}

} // namespace browserdirector::network
