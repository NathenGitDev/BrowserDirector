#include "browserdirector/font/text.hpp"

#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb.h>
#include <hb-ft.h>
#ifndef _WIN32
#include <fontconfig/fontconfig.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

namespace browserdirector::font {
namespace {

std::vector<std::filesystem::path> font_candidates(const std::string& family,
                                                    int weight, bool italic) {
    std::vector<std::filesystem::path> paths;
    const std::string f = family;
#ifdef _WIN32
    wchar_t windows_dir[MAX_PATH]{};
    const UINT length = GetWindowsDirectoryW(windows_dir, MAX_PATH);
    if (length > 0 && length < MAX_PATH) {
        const auto root = std::filesystem::path(windows_dir) / L"Fonts";
        const bool bold = weight >= 600;
        const std::wstring suffix = italic ? (bold ? L"bi.ttf" : L"i.ttf")
                                           : (bold ? L"bd.ttf" : L".ttf");
        if (f == "serif" || f.find("Times") != std::string::npos)
            paths.push_back(root / (L"times" + suffix));
        else if (f.find("mono") != std::string::npos || f.find("Courier") != std::string::npos)
            paths.push_back(root / (L"cour" + suffix));
        else
            paths.push_back(root / (L"arial" + suffix));
        paths.push_back(root / L"segoeui.ttf");
        paths.push_back(root / L"arial.ttf");
    }
#else
    const bool bold = weight >= 600;
    const std::string style = bold ? (italic ? "-BoldOblique" : "-Bold")
                                   : (italic ? "-Oblique" : "");
    if (f.find("mono") != std::string::npos || f.find("Courier") != std::string::npos)
        paths.emplace_back("/usr/share/fonts/truetype/dejavu/DejaVuSansMono" + style + ".ttf");
    if (f == "serif" || f.find("Times") != std::string::npos)
        paths.emplace_back("/usr/share/fonts/truetype/dejavu/DejaVuSerif" + style + ".ttf");
    paths.emplace_back("/usr/share/fonts/truetype/dejavu/DejaVuSans" + style + ".ttf");
    paths.emplace_back(std::string("/usr/share/fonts/truetype/liberation2/LiberationSans") +
                       (bold ? (italic ? "-BoldItalic.ttf" : "-Bold.ttf")
                             : (italic ? "-Italic.ttf" : "-Regular.ttf")));
    paths.emplace_back("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf");
#endif
    return paths;
}

std::filesystem::path resolve_font(const std::string& family, int weight, bool italic, bool right_to_left) {
#ifndef _WIN32
    if (FcInit()) {
        FcPattern* pattern = FcPatternCreate();
        if (pattern) {
            FcPatternAddString(pattern, FC_FAMILY,
                reinterpret_cast<const FcChar8*>(family.c_str()));
            const int fc_weight = weight >= 700 ? FC_WEIGHT_BOLD :
                (weight <= 300 ? FC_WEIGHT_LIGHT : FC_WEIGHT_REGULAR);
            FcPatternAddInteger(pattern, FC_WEIGHT, fc_weight);
            FcPatternAddInteger(pattern, FC_SLANT, italic ? FC_SLANT_ITALIC : FC_SLANT_ROMAN);
            FcConfigSubstitute(nullptr, pattern, FcMatchPattern);
            FcDefaultSubstitute(pattern);
            FcResult match_result{};
            FcPattern* match = FcFontMatch(nullptr, pattern, &match_result);
            FcPatternDestroy(pattern);
            if (match) {
                FcChar8* file = nullptr;
                std::filesystem::path selected;
                if (FcPatternGetString(match, FC_FILE, 0, &file) == FcResultMatch && file)
                    selected = reinterpret_cast<const char*>(file);
                FcPatternDestroy(match);
                if (!selected.empty()) return selected;
            }
        }
    }
#endif
    for (const auto& path : font_candidates(family, weight, italic)) {
        std::error_code error;
        if (std::filesystem::is_regular_file(path, error)) return path;
    }
    throw std::runtime_error("No usable system font was found for family: " + family);
}

class Face {
public:
    explicit Face(const ShapedText& run) {
        if (FT_Init_FreeType(&library_) != 0)
            throw std::runtime_error("FreeType initialization failed");
        if (FT_New_Face(library_, run.font_file.c_str(), 0, &face_) != 0) {
            FT_Done_FreeType(library_);
            library_ = nullptr;
            throw std::runtime_error("FreeType could not open font: " + run.font_file);
        }
    }
    ~Face() {
        if (face_) FT_Done_Face(face_);
        if (library_) FT_Done_FreeType(library_);
    }
    FT_Face get() const { return face_; }
private:
    FT_Library library_{nullptr};
    FT_Face face_{nullptr};
};

void set_size(FT_Face face, double size) {
    if (!std::isfinite(size) || size <= 0.0 || size > 512.0)
        throw std::invalid_argument("Font size must be between 0 and 512 CSS pixels");
    if (FT_Set_Char_Size(face, 0, static_cast<FT_F26Dot6>(std::lround(size * 64.0)),
                         72, 72) != 0)
        throw std::runtime_error("FreeType could not set the requested font size");
}

} // namespace

ShapedText TextShaper::shape(const std::string& utf8, double pixel_size,
                             const std::string& family, int weight, bool italic, bool right_to_left) {
    ShapedText result;
    if (utf8.empty()) return result;
    result.font_file = resolve_font(family, weight, italic).string();
    result.pixel_size = pixel_size;
    Face face(result);
    set_size(face.get(), pixel_size);
    result.ascent = face.get()->size->metrics.ascender / 64.0;
    result.descent = -face.get()->size->metrics.descender / 64.0;
    result.line_height = face.get()->size->metrics.height / 64.0;

    hb_font_t* hb_font = hb_ft_font_create_referenced(face.get());
    hb_buffer_t* buffer = hb_buffer_create();
    if (!hb_font || !buffer) {
        if (buffer) hb_buffer_destroy(buffer);
        if (hb_font) hb_font_destroy(hb_font);
        throw std::runtime_error("HarfBuzz could not allocate a shaping buffer");
    }
    hb_buffer_add_utf8(buffer, utf8.data(), static_cast<int>(utf8.size()), 0,
                       static_cast<int>(utf8.size()));
    hb_buffer_guess_segment_properties(buffer);
    if (right_to_left) hb_buffer_set_direction(buffer, HB_DIRECTION_RTL);
    hb_shape(hb_font, buffer, nullptr, 0);
    unsigned count = 0;
    const auto* infos = hb_buffer_get_glyph_infos(buffer, &count);
    const auto* positions = hb_buffer_get_glyph_positions(buffer, &count);
    result.glyphs.reserve(count);
    double pen_x = 0.0;
    double pen_y = 0.0;
    for (unsigned i = 0; i < count; ++i) {
        result.glyphs.push_back({infos[i].codepoint,
            pen_x + positions[i].x_offset / 64.0,
            pen_y - positions[i].y_offset / 64.0});
        pen_x += positions[i].x_advance / 64.0;
        pen_y += positions[i].y_advance / 64.0;
    }
    // HarfBuzz emits RTL runs with negative horizontal advances. Normalize
    // their origin so the painter can place every run in a left-to-right
    // surface coordinate system without reversing the glyph sequence.
    const double run_left = std::min(0.0, pen_x);
    const double run_right = std::max(0.0, pen_x);
    for (auto& glyph : result.glyphs) glyph.x -= run_left;
    result.advance = run_right - run_left;
    hb_buffer_destroy(buffer);
    hb_font_destroy(hb_font);
    return result;
}

void TextShaper::rasterize(const ShapedText& run, double origin_x, double baseline_y,
    const std::function<void(int, int, std::uint8_t)>& pixel) {
    if (run.glyphs.empty() || run.font_file.empty() || !pixel) return;
    Face face(run);
    set_size(face.get(), run.pixel_size);
    for (const auto& glyph : run.glyphs) {
        if (FT_Load_Glyph(face.get(), glyph.index, FT_LOAD_DEFAULT) != 0 ||
            FT_Render_Glyph(face.get()->glyph, FT_RENDER_MODE_NORMAL) != 0)
            continue;
        const auto& bitmap = face.get()->glyph->bitmap;
        const int left = static_cast<int>(std::floor(origin_x + glyph.x)) +
                         face.get()->glyph->bitmap_left;
        const int top = static_cast<int>(std::floor(baseline_y - glyph.y)) -
                        face.get()->glyph->bitmap_top;
        for (unsigned row = 0; row < bitmap.rows; ++row) {
            const auto* source = bitmap.buffer +
                (bitmap.pitch >= 0 ? row * static_cast<unsigned>(bitmap.pitch)
                                   : (bitmap.rows - 1 - row) * static_cast<unsigned>(-bitmap.pitch));
            for (unsigned column = 0; column < bitmap.width; ++column) {
                std::uint8_t coverage = 0;
                if (bitmap.pixel_mode == FT_PIXEL_MODE_GRAY) coverage = source[column];
                else if (bitmap.pixel_mode == FT_PIXEL_MODE_MONO)
                    coverage = (source[column / 8] & (0x80U >> (column % 8))) ? 255 : 0;
                if (coverage) pixel(left + static_cast<int>(column),
                                    top + static_cast<int>(row), coverage);
            }
        }
    }
}

} // namespace browserdirector::font
