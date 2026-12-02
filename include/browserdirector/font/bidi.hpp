#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace browserdirector::font {

enum class BaseDirection {
    Auto,
    LeftToRight,
    RightToLeft
};

struct BidiResult {
    // Maps each visual-order codepoint index to its logical-order index.
    std::vector<std::uint32_t> visual_to_logical;
    // Unicode Bidirectional Algorithm embedding level for each logical codepoint.
    std::vector<std::uint8_t> embedding_levels;
    BaseDirection resolved_direction{BaseDirection::LeftToRight};
};

class BidiResolver {
public:
    // Resolves Unicode paragraph direction and visual ordering with FriBidi.
    // Invalid UTF-8 is replaced with U+FFFD before analysis.
    [[nodiscard]] static BidiResult resolve(
        const std::string& utf8, BaseDirection direction = BaseDirection::Auto);
};

} // namespace browserdirector::font
