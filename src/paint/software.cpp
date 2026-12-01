#include "browserdirector/paint/software.hpp"
#include "browserdirector/font/text.hpp"

#include <algorithm>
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
                                Color color, double font_size,
                                const std::string& font_family, int font_weight,
                                bool italic) {
    if (text.empty() || color.alpha == 0 || !std::isfinite(font_size) ||
        font_size <= 0.0 || !std::isfinite(rect.x) || !std::isfinite(rect.y) ||
        !std::isfinite(rect.width) || !std::isfinite(rect.height)) return;
    const auto run = font::TextShaper::shape(text, font_size, font_family,
                                              font_weight, italic);
    const double baseline = rect.y + (rect.height - run.line_height) / 2.0 + run.ascent;
    font::TextShaper::rasterize(run, rect.x, baseline,
        [&](int x, int y, std::uint8_t coverage) {
            if (x < rect.x || y < rect.y || x >= rect.x + rect.width ||
                y >= rect.y + rect.height) return;
            Color source = color;
            source.alpha = static_cast<unsigned char>(
                (static_cast<unsigned>(color.alpha) * coverage + 127U) / 255U);
            blend_pixel(x, y, source);
        });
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
