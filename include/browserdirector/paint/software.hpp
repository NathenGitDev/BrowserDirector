#pragma once

#include "browserdirector/paint/paint.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace browserdirector::paint {

class SoftwareSurface final : public Painter {
public:
    SoftwareSurface(std::size_t width, std::size_t height,
                    Color background = {255, 255, 255, 255});

    [[nodiscard]] std::size_t width() const noexcept;
    [[nodiscard]] std::size_t height() const noexcept;
    [[nodiscard]] Color pixel_at(std::size_t x, std::size_t y) const;
    [[nodiscard]] const std::vector<Color>& pixels() const noexcept;

    void fill_rect(const layout::Rect& rect, Color color) override;
    void draw_text(const layout::Rect& rect, const std::string& text,
                   Color color, double font_size, const std::string& font_family = "sans-serif",
                   int font_weight = 400, bool italic = false, bool right_to_left = false) override;
    [[nodiscard]] bool write_bmp(const std::string& path,
                                 std::string* error = nullptr) const;

private:
    std::size_t width_{0};
    std::size_t height_{0};
    std::vector<Color> pixels_;
    void blend_pixel(int x, int y, Color color);
};

} // namespace browserdirector::paint
