#pragma once

#include "browserdirector/html/dom.hpp"

#include <memory>
#include <string_view>

namespace browserdirector::html {
struct ParseOptions {
    std::size_t maximum_input_bytes{8U * 1024U * 1024U};
    std::size_t maximum_nodes{250000};
};
class Parser {
public:
    explicit Parser(ParseOptions options = {});
    [[nodiscard]] std::unique_ptr<Node> parse(std::string_view source) const;
private:
    ParseOptions options_;
};
} // namespace browserdirector::html
