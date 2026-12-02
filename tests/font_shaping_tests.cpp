#include "browserdirector/font/text.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

int main() {
    using browserdirector::font::TextShaper;
    const auto plain = TextShaper::shape("office", 18.0, "sans-serif");
    const auto ligature = TextShaper::shape("ffi", 18.0, "sans-serif");
    const auto pair = TextShaper::shape("AV", 24.0, "sans-serif");
    const auto a = TextShaper::shape("A", 24.0, "sans-serif");
    const auto mono_i = TextShaper::shape("iii", 18.0, "monospace");
    const auto mono_w = TextShaper::shape("WWW", 18.0, "monospace");
    const auto v = TextShaper::shape("V", 24.0, "sans-serif");
    const auto combining = TextShaper::shape("e\xCC\x81", 18.0, "sans-serif");
    const auto arabic = TextShaper::shape("\xD9\x85\xD8\xB1\xD8\xAD\xD8\xA8\xD8\xA7", 18.0, "sans-serif");
    const auto opening_ltr = TextShaper::shape("(", 18.0, "sans-serif");
    const auto opening_rtl = TextShaper::shape("(", 18.0, "sans-serif", 400, false, true);
    const auto closing_ltr = TextShaper::shape(")", 18.0, "sans-serif");


    assert(!plain.glyphs.empty());
    assert(ligature.advance > 0.0 && ligature.line_height > 0.0);
    assert(ligature.glyphs.size() <= 3);
    assert(pair.advance > 0.0 && a.advance > 0.0 && v.advance > 0.0);
    assert(pair.advance <= a.advance + v.advance + 0.01);
    assert(std::isfinite(combining.advance) && combining.advance > 0.0);
    assert(!arabic.glyphs.empty() && arabic.advance > 0.0);
    assert(!opening_ltr.glyphs.empty() && !opening_rtl.glyphs.empty());
    // Unicode paired punctuation is mirrored for odd-level RTL runs.
    assert(opening_rtl.glyphs.front().index == closing_ltr.glyphs.front().index);
    for (const auto& glyph : arabic.glyphs) {
        assert(std::isfinite(glyph.x));
        assert(glyph.x >= 0.0);
    }
    assert(plain.font_file == ligature.font_file);
    assert(std::abs(mono_i.advance - mono_w.advance) < 0.05);

    std::cout << "BrowserDirector HarfBuzz/FreeType shaping tests passed\n";
}
