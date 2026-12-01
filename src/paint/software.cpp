#include "browserdirector/paint/software.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <utility>

namespace browserdirector::paint {
namespace {

constexpr std::size_t maximum_dimension = 16384;
constexpr std::size_t maximum_pixels = 64U * 1024U * 1024U;

using Glyph = std::array<std::uint8_t, 7>;

// Compact 5x7 pixel font. Lowercase ASCII is intentionally mapped to uppercase;
// unsupported Unicode codepoints receive a visible replacement glyph.
Glyph glyph_for(unsigned char ch) {
    if (ch >= 'a' && ch <= 'z') ch = static_cast<unsigned char>(ch - 'a' + 'A');
    switch (ch) {
    case 'A': return {14,17,17,31,17,17,17};
    case 'B': return {30,17,17,30,17,17,30};
    case 'C': return {14,17,16,16,16,17,14};
    case 'D': return {30,17,17,17,17,17,30};
    case 'E': return {31,16,16,30,16,16,31};
    case 'F': return {31,16,16,30,16,16,16};
    case 'G': return {14,17,16,23,17,17,15};
    case 'H': return {17,17,17,31,17,17,17};
    case 'I': return {14,4,4,4,4,4,14};
    case 'J': return {7,2,2,2,18,18,12};
    case 'K': return {17,18,20,24,20,18,17};
    case 'L': return {16,16,16,16,16,16,31};
    case 'M': return {17,27,21,21,17,17,17};
    case 'N': return {17,25,21,19,17,17,17};
    case 'O': return {14,17,17,17,17,17,14};
    case 'P': return {30,17,17,30,16,16,16};
    case 'Q': return {14,17,17,17,21,18,13};
    case 'R': return {30,17,17,30,20,18,17};
    case 'S': return {15,16,16,14,1,1,30};
    case 'T': return {31,4,4,4,4,4,4};
    case 'U': return {17,17,17,17,17,17,14};
    case 'V': return {17,17,17,17,17,10,4};
    case 'W': return {17,17,17,21,21,21,10};
    case 'X': return {17,17,10,4,10,17,17};
    case 'Y': return {17,17,10,4,4,4,4};
    case 'Z': return {31,1,2,4,8,16,31};
    case '0': return {14,17,19,21,25,17,14};
    case '1': return {4,12,4,4,4,4,14};
    case '2': return {14,17,1,2,4,8,31};
    case '3': return {30,1,1,14,1,1,30};
    case '4': return {2,6,10,18,31,2,2};
    case '5': return {31,16,16,30,1,1,30};
    case '6': return {14,16,16,30,17,17,14};
    case '7': return {31,1,2,4,8,8,8};
    case '8': return {14,17,17,14,17,17,14};
    case '9': return {14,17,17,15,1,1,14};
    case '.': return {0,0,0,0,0,12,12};
    case ',': return {0,0,0,0,4,4,8};
    case ':': return {0,12,12,0,12,12,0};
    case ';': return {0,12,12,0,4,4,8};
    case '!': return {4,4,4,4,4,0,4};
    case '?': return {14,17,1,2,4,0,4};
    case '-': return {0,0,0,31,0,0,0};
    case '_': return {0,0,0,0,0,0,31};
    case '+': return {0,4,4,31,4,4,0};
    case '=': return {0,31,0,31,0,0,0};
    case '/': return {1,2,2,4,8,8,16};
    case '\\': return {16,8,8,4,2,2,1};
    case '\'': return {4,4,8,0,0,0,0};
    case '"': return {10,10,20,0,0,0,0};
    case '(': return {2,4,8,8,8,4,2};
    case ')': return {8,4,2,2,2,4,8};
    case '[': return {14,8,8,8,8,8,14};
    case ']': return {14,2,2,2,2,2,14};
    case '<': return {2,4,8,16,8,4,2};
    case '>': return {8,4,2,1,2,4,8};
    case '*': return {0,17,10,31,10,17,0};
    case '#': return {10,31,10,10,31,10,0};
    case '%': return {17,2,4,8,16,17,0};
    case '&': return {12,18,20,8,21,18,13};
    case '@': return {14,17,23,21,23,16,14};
    case ' ': return {0,0,0,0,0,0,0};
    default: return {31,17,21,21,21,17,31};
    }
}

void write_u16(std::ostream& out, std::uint16_t value) {
    const char bytes[2] = {
        static_cast<char>(value & 0xFFU),
        static_cast<char>((value >> 8) & 0xFFU)
    };
    out.write(bytes, 2);
}

void write_u32(std::ostream& out, std::uint32_t value) {
    const char bytes[4] = {
        static_cast<char>(value & 0xFFU),
        static_cast<char>((value >> 8) & 0xFFU),
        static_cast<char>((value >> 16) & 0xFFU),
        static_cast<char>((value >> 24) & 0xFFU)
    };
    out.write(bytes, 4);
}

} // namespace

SoftwareSurface::SoftwareSurface(std::size_t width, std::size_t height, Color background)
    : width_(width), height_(height) {
    if (width == 0 || height == 0 || width > maximum_dimension ||
        height > maximum_dimension || width > maximum_pixels / height) {
        throw std::invalid_argument("Raster surface dimensions exceed safety limits");
    }
    pixels_.assign(width * height, background);
}

std::size_t SoftwareSurface::width() const noexcept { return width_; }
std::size_t SoftwareSurface::height() const noexcept { return height_; }
const std::vector<Color>& SoftwareSurface::pixels() const noexcept { return pixels_; }

Color SoftwareSurface::pixel_at(std::size_t x, std::size_t y) const {
    if (x >= width_ || y >= height_) throw std::out_of_range("Raster pixel is outside the surface");
    return pixels_[y * width_ + x];
}

void SoftwareSurface::blend_pixel(int x, int y, Color source) {
    if (x < 0 || y < 0 || static_cast<std::size_t>(x) >= width_ ||
        static_cast<std::size_t>(y) >= height_ || source.alpha == 0) return;
    auto& destination = pixels_[static_cast<std::size_t>(y) * width_ +
                                static_cast<std::size_t>(x)];
    if (source.alpha == 255) {
        destination = source;
        return;
    }
    const unsigned alpha = source.alpha;
    const unsigned inverse = 255U - alpha;
    destination.red = static_cast<unsigned char>((source.red * alpha +
        destination.red * inverse + 127U) / 255U);
    destination.green = static_cast<unsigned char>((source.green * alpha +
        destination.green * inverse + 127U) / 255U);
    destination.blue = static_cast<unsigned char>((source.blue * alpha +
        destination.blue * inverse + 127U) / 255U);
    destination.alpha = 255;
}

void SoftwareSurface::fill_rect(const layout::Rect& rect, Color color) {
    if (color.alpha == 0 || !std::isfinite(rect.x) || !std::isfinite(rect.y) ||
        !std::isfinite(rect.width) || !std::isfinite(rect.height) ||
        rect.width <= 0.0 || rect.height <= 0.0) return;
    const double left_value = std::floor(rect.x);
    const double top_value = std::floor(rect.y);
    const double right_value = std::ceil(rect.x + rect.width);
    const double bottom_value = std::ceil(rect.y + rect.height);
    const int left = static_cast<int>(std::clamp(left_value, 0.0, static_cast<double>(width_)));
    const int top = static_cast<int>(std::clamp(top_value, 0.0, static_cast<double>(height_)));
    const int right = static_cast<int>(std::clamp(right_value, 0.0, static_cast<double>(width_)));
    const int bottom = static_cast<int>(std::clamp(bottom_value, 0.0, static_cast<double>(height_)));
    if (color.alpha == 255) {
        const auto row_width = static_cast<std::size_t>(right - left);
        for (int y = top; y < bottom; ++y) {
            auto begin = pixels_.begin() + static_cast<std::ptrdiff_t>(
                static_cast<std::size_t>(y) * width_ + static_cast<std::size_t>(left));
            std::fill_n(begin, row_width, color);
        }
        return;
    }
    for (int y = top; y < bottom; ++y) {
        auto index = static_cast<std::size_t>(y) * width_ + static_cast<std::size_t>(left);
        for (int x = left; x < right; ++x, ++index) {
            auto& destination = pixels_[index];
            const unsigned alpha = color.alpha;
            const unsigned inverse = 255U - alpha;
            destination.red = static_cast<unsigned char>((color.red * alpha + destination.red * inverse + 127U) / 255U);
            destination.green = static_cast<unsigned char>((color.green * alpha + destination.green * inverse + 127U) / 255U);
            destination.blue = static_cast<unsigned char>((color.blue * alpha + destination.blue * inverse + 127U) / 255U);
            destination.alpha = 255;
        }
    }
}

void SoftwareSurface::draw_text(const layout::Rect& rect, const std::string& text,
                                Color color, double font_size) {
    if (text.empty() || color.alpha == 0 || !std::isfinite(font_size) ||
        font_size <= 0.0 || !std::isfinite(rect.x) || !std::isfinite(rect.y) ||
        !std::isfinite(rect.width) || !std::isfinite(rect.height)) return;
    const int scale = std::clamp(static_cast<int>(std::lround(font_size / 14.0)), 1, 8);
    const int glyph_width = 5 * scale;
    const int glyph_height = 7 * scale;
    const int advance = 6 * scale;
    const int origin_y = static_cast<int>(std::lround(rect.y +
        std::max(0.0, (rect.height - glyph_height) / 2.0)));
    int cursor_x = static_cast<int>(std::lround(rect.x));

    for (std::size_t i = 0; i < text.size();) {
        const auto ch = static_cast<unsigned char>(text[i]);
        unsigned char glyph_char = ch;
        std::size_t bytes = 1;
        if (ch >= 0x80) {
            glyph_char = '?';
            if ((ch & 0xE0) == 0xC0) bytes = 2;
            else if ((ch & 0xF0) == 0xE0) bytes = 3;
            else if ((ch & 0xF8) == 0xF0) bytes = 4;
        }
        i += std::min(bytes, text.size() - i);
        if (glyph_char == '\n' || glyph_char == '\r') {
            cursor_x = static_cast<int>(std::lround(rect.x));
            continue;
        }
        const auto glyph = glyph_for(glyph_char);
        for (int row = 0; row < 7; ++row) {
            for (int column = 0; column < 5; ++column) {
                if ((glyph[static_cast<std::size_t>(row)] &
                     static_cast<std::uint8_t>(1U << (4 - column))) == 0) continue;
                for (int dy = 0; dy < scale; ++dy)
                    for (int dx = 0; dx < scale; ++dx) {
                        const int px = cursor_x + column * scale + dx;
                        const int py = origin_y + row * scale + dy;
                        if (px >= rect.x && px < rect.x + rect.width &&
                            py >= rect.y && py < rect.y + rect.height)
                            blend_pixel(px, py, color);
                    }
            }
        }
        cursor_x += advance;
        if (cursor_x >= rect.x + rect.width) break;
    }
    (void)glyph_width;
}

bool SoftwareSurface::write_bmp(const std::string& path, std::string* error) const {
    const std::size_t row_bytes = width_ * 3U;
    const std::size_t stride = (row_bytes + 3U) & ~std::size_t(3U);
    const std::size_t image_bytes = stride * height_;
    const std::size_t file_bytes = 54U + image_bytes;
    if (file_bytes > std::numeric_limits<std::uint32_t>::max()) {
        if (error) *error = "BMP output exceeds the 32-bit file format limit";
        return false;
    }
    std::ofstream output(path, std::ios::binary);
    if (!output) {
        if (error) *error = "Could not open output image: " + path;
        return false;
    }
    output.put('B');
    output.put('M');
    write_u32(output, static_cast<std::uint32_t>(file_bytes));
    write_u16(output, 0);
    write_u16(output, 0);
    write_u32(output, 54);
    write_u32(output, 40);
    write_u32(output, static_cast<std::uint32_t>(width_));
    write_u32(output, static_cast<std::uint32_t>(height_));
    write_u16(output, 1);
    write_u16(output, 24);
    write_u32(output, 0);
    write_u32(output, static_cast<std::uint32_t>(image_bytes));
    write_u32(output, 2835);
    write_u32(output, 2835);
    write_u32(output, 0);
    write_u32(output, 0);

    const char padding[3] = {0, 0, 0};
    const std::size_t padding_bytes = stride - row_bytes;
    for (std::size_t row = height_; row-- > 0;) {
        for (std::size_t x = 0; x < width_; ++x) {
            const auto& pixel = pixels_[row * width_ + x];
            const char bgr[3] = {static_cast<char>(pixel.blue),
                                 static_cast<char>(pixel.green),
                                 static_cast<char>(pixel.red)};
            output.write(bgr, 3);
        }
        output.write(padding, static_cast<std::streamsize>(padding_bytes));
    }
    if (!output) {
        if (error) *error = "Failed while writing BMP output: " + path;
        return false;
    }
    return true;
}

} // namespace browserdirector::paint
