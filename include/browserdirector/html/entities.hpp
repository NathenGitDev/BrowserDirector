#pragma once

#include <string>
#include <string_view>

namespace browserdirector::html {

// Decodes numeric character references and a practical core set of named
// HTML entities. Unknown references are preserved verbatim.
[[nodiscard]] std::string decode_character_references(std::string_view input);

} // namespace browserdirector::html
