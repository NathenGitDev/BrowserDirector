#pragma once

#include <string>
#include <string_view>

namespace browserdirector {

struct Url {
    std::string scheme;
    std::string host;
    std::string port;
    std::string path{"/"};
    std::string query;
    std::string fragment;
    bool has_authority{false};

    [[nodiscard]] bool valid() const noexcept;
    [[nodiscard]] bool is_http() const noexcept;
    [[nodiscard]] std::string origin() const;
    [[nodiscard]] std::string request_target() const;
    [[nodiscard]] std::string serialize() const;
};

[[nodiscard]] Url parse_url(std::string_view input);
[[nodiscard]] Url resolve_url(const Url& base, std::string_view reference);

} // namespace browserdirector
