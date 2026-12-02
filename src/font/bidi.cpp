#include "browserdirector/font/bidi.hpp"

#include <fribidi.h>

#include <limits>
#include <stdexcept>
#include <vector>

namespace browserdirector::font {
namespace {

std::vector<FriBidiChar> decode_utf8(const std::string& input) {
    std::vector<FriBidiChar> output;
    output.reserve(input.size());
    for (std::size_t i = 0; i < input.size();) {
        const auto lead = static_cast<unsigned char>(input[i]);
        std::size_t count = 1;
        std::uint32_t value = lead;
        if (lead >= 0xC2 && lead <= 0xDF) {
            count = 2; value = lead & 0x1F;
        } else if (lead >= 0xE0 && lead <= 0xEF) {
            count = 3; value = lead & 0x0F;
        } else if (lead >= 0xF0 && lead <= 0xF4) {
            count = 4; value = lead & 0x07;
        }
        bool valid = lead <= 0x7F || (count > 1 && i + count <= input.size());
        if (valid) {
            for (std::size_t j = 1; j < count; ++j) {
                const auto next = static_cast<unsigned char>(input[i + j]);
                if ((next & 0xC0) != 0x80) { valid = false; break; }
                value = (value << 6) | (next & 0x3F);
            }
            if ((count == 2 && value < 0x80) ||
                (count == 3 && (value < 0x800 || (value >= 0xD800 && value <= 0xDFFF))) ||
                (count == 4 && (value < 0x10000 || value > 0x10FFFF)))
                valid = false;
        }
        if (valid) {
            output.push_back(static_cast<FriBidiChar>(value));
            i += count;
        } else {
            output.push_back(static_cast<FriBidiChar>(0xFFFD));
            ++i;
        }
    }
    return output;
}

} // namespace

BidiResult BidiResolver::resolve(const std::string& utf8, BaseDirection direction) {
    const auto logical = decode_utf8(utf8);
    if (logical.size() > static_cast<std::size_t>(std::numeric_limits<FriBidiStrIndex>::max()))
        throw std::length_error("Bidirectional text paragraph is too long");

    BidiResult result;
    const auto count = static_cast<FriBidiStrIndex>(logical.size());
    result.visual_to_logical.resize(logical.size());
    result.embedding_levels.resize(logical.size());
    if (logical.empty()) return result;

    std::vector<FriBidiChar> visual(logical.size());
    std::vector<FriBidiStrIndex> logical_to_visual(logical.size());
    std::vector<FriBidiStrIndex> visual_to_logical(logical.size());
    std::vector<FriBidiLevel> levels(logical.size());
    FriBidiParType base = direction == BaseDirection::LeftToRight ? FRIBIDI_PAR_LTR :
        direction == BaseDirection::RightToLeft ? FRIBIDI_PAR_RTL : FRIBIDI_PAR_ON;

    // The return value is the maximum embedding level, so zero is a valid
    // result for an entirely left-to-right paragraph.
    fribidi_log2vis(logical.data(), count, &base, visual.data(),
                    logical_to_visual.data(), visual_to_logical.data(), levels.data());
    for (std::size_t i = 0; i < logical.size(); ++i) {
        result.visual_to_logical[i] = static_cast<std::uint32_t>(visual_to_logical[i]);
        result.embedding_levels[i] = static_cast<std::uint8_t>(levels[i]);
    }

    result.resolved_direction = FRIBIDI_IS_RTL(base)
        ? BaseDirection::RightToLeft : BaseDirection::LeftToRight;
    return result;
}

} // namespace browserdirector::font
