#include "browserdirector/url.hpp"

#include <algorithm>
#include <cctype>
#include <vector>

namespace browserdirector {
namespace {
std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}
bool has_scheme(std::string_view value, std::size_t& colon) {
    colon = value.find(':');
    if (colon == std::string_view::npos || colon == 0) return false;
    for (std::size_t i = 0; i < colon; ++i) {
        const unsigned char c = static_cast<unsigned char>(value[i]);
        if (!(std::isalpha(c) || (i && (std::isdigit(c) || c == '+' || c == '-' || c == '.'))))
            return false;
    }
    return std::isalpha(static_cast<unsigned char>(value.front())) != 0;
}
std::string normalize_path(std::string path) {
    const bool absolute = !path.empty() && path.front() == '/';
    const bool trailing = !path.empty() && path.back() == '/';
    std::vector<std::string> parts;
    std::size_t start = 0;
    while (start <= path.size()) {
        const auto end = path.find('/', start);
        const auto part = path.substr(start, end == std::string::npos ? end : end - start);
        if (part == "..") { if (!parts.empty()) parts.pop_back(); }
        else if (!part.empty() && part != ".") parts.push_back(part);
        if (end == std::string::npos) break;
        start = end + 1;
    }
    std::string out = absolute ? "/" : "";
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i) out += '/';
        out += parts[i];
    }
    if (trailing && !out.empty() && out.back() != '/') out += '/';
    if (out.empty() && absolute) out = "/";
    return out;
}
void split_suffix(std::string_view input, Url& out) {
    auto hash = input.find('#');
    if (hash != std::string_view::npos) {
        out.fragment = std::string(input.substr(hash + 1));
        input = input.substr(0, hash);
    }
    auto question = input.find('?');
    if (question != std::string_view::npos) {
        out.query = std::string(input.substr(question + 1));
        input = input.substr(0, question);
    }
    out.path = input.empty() ? "/" : std::string(input);
}
} // namespace

bool Url::valid() const noexcept { return !scheme.empty() && (!has_authority || !host.empty()); }
bool Url::is_http() const noexcept { return scheme == "http" || scheme == "https"; }
std::string Url::origin() const {
    if (!has_authority) return {};
    std::string value = scheme + "://" + host;
    if (!port.empty()) value += ":" + port;
    return value;
}
std::string Url::request_target() const {
    std::string value = path.empty() ? "/" : path;
    if (!query.empty()) value += "?" + query;
    return value;
}
std::string Url::serialize() const {
    std::string value;
    if (!scheme.empty()) value += scheme + ":";
    if (has_authority) value += "//" + host + (port.empty() ? "" : ":" + port);
    value += path;
    if (!query.empty()) value += "?" + query;
    if (!fragment.empty()) value += "#" + fragment;
    return value;
}

Url parse_url(std::string_view input) {
    Url out;
    std::size_t colon = 0;
    if (!has_scheme(input, colon)) return out;
    out.scheme = lower(std::string(input.substr(0, colon)));
    input.remove_prefix(colon + 1);
    if (input.substr(0, 2) == "//") {
        out.has_authority = true;
        input.remove_prefix(2);
        const auto end = input.find_first_of("/?#");
        std::string authority(input.substr(0, end));
        input = end == std::string_view::npos ? std::string_view{} : input.substr(end);
        const auto at = authority.rfind('@');
        if (at != std::string::npos) authority.erase(0, at + 1);
        if (!authority.empty() && authority.front() == '[') {
            const auto close = authority.find(']');
            if (close != std::string::npos) {
                out.host = lower(authority.substr(0, close + 1));
                if (close + 1 < authority.size() && authority[close + 1] == ':')
                    out.port = authority.substr(close + 2);
            }
        } else {
            const auto p = authority.rfind(':');
            if (p != std::string::npos && authority.find(':') == p) {
                out.host = lower(authority.substr(0, p));
                out.port = authority.substr(p + 1);
            } else out.host = lower(authority);
        }
    }
    split_suffix(input, out);
    if (out.has_authority) out.path = normalize_path(out.path);
    return out;
}

Url resolve_url(const Url& base, std::string_view reference) {
    std::size_t colon = 0;
    if (has_scheme(reference, colon)) return parse_url(reference);
    if (reference.substr(0, 2) == "//") return parse_url(base.scheme + ":" + std::string(reference));
    Url result = base;
    result.fragment.clear();
    if (!reference.empty() && reference.front() == '#') {
        result.fragment = std::string(reference.substr(1));
        return result;
    }
    if (!reference.empty() && reference.front() == '?') {
        result.query = std::string(reference.substr(1));
        return result;
    }
    Url suffix;
    split_suffix(reference, suffix);
    result.query = suffix.query;
    result.fragment = suffix.fragment;
    if (!suffix.path.empty()) {
        if (suffix.path.front() == '/') result.path = normalize_path(suffix.path);
        else {
            auto slash = result.path.rfind('/');
            const std::string directory = slash == std::string::npos ? "/" : result.path.substr(0, slash + 1);
            result.path = normalize_path(directory + suffix.path);
        }
    }
    return result;
}
} // namespace browserdirector
