#pragma once

#include "browserdirector/html/dom.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

namespace browserdirector::xml {

struct ParseOptions {
    std::size_t maximum_input_bytes{8U * 1024U * 1024U};
    std::size_t maximum_nodes{250000};
};

struct ParseResult {
    std::unique_ptr<html::Node> document;
    bool success{false};
    std::string error;
    std::size_t error_offset{0};
};

class Parser {
public:
    explicit Parser(ParseOptions options = {});
    [[nodiscard]] ParseResult parse(std::string_view source) const;
private:
    ParseOptions options_;
};

} // namespace browserdirector::xml
