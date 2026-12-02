#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace browserdirector::font {

struct Glyph {
    std::uint32_t index{0};
    double x{0};
    double y{0};
};

struct ShapedText {
    std::string font_file;
    double pixel_size{0};
    double advance{0};
    double ascent{0};
    double descent{0};
    double line_height{0};
    std::vector<Glyph> glyphs;
};

class TextShaper {
public:
    // Uses HarfBuzz for OpenType shaping and FreeType for real font metrics.
    [[nodiscard]] static ShapedText shape(const std::string& utf8, double pixel_size,
        const std::string& family = "sans-serif", int weight = 400, bool italic = false, bool right_to_left = false);

    // Emits anti-aliased glyph coverage at the supplied baseline.
    static void rasterize(const ShapedText& run, double origin_x, double baseline_y,
        const std::function<void(int, int, std::uint8_t)>& pixel);
};

} // namespace browserdirector::font
