#include "browserdirector/paint/software.hpp"

#include <cassert>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>

int main() {
    using namespace browserdirector;
    paint::SoftwareSurface surface(32, 24, {255, 255, 255, 255});
    surface.fill_rect({-4, 2, 12, 8}, {255, 0, 0, 255});
    auto pixel = surface.pixel_at(0, 3);
    assert(pixel.red == 255 && pixel.green == 0 && pixel.blue == 0);
    pixel = surface.pixel_at(10, 3);
    assert(pixel.red == 255 && pixel.green == 255 && pixel.blue == 255);

    surface.fill_rect({2, 2, 2, 2}, {0, 0, 255, 128});
    pixel = surface.pixel_at(2, 2);
    assert(pixel.red >= 126 && pixel.red <= 128);
    assert(pixel.blue >= 127 && pixel.blue <= 129);

    surface.draw_text({2, 12, 24, 10}, "A1?", {0, 0, 0, 255}, 14.0);
    bool found_ink = false;
    for (std::size_t y = 12; y < 22; ++y)
        for (std::size_t x = 2; x < 26; ++x) {
            const auto p = surface.pixel_at(x, y);
            if (p.red == 0 && p.green == 0 && p.blue == 0) found_ink = true;
        }
    assert(found_ink);

    const std::string path = "browserdirector-software-paint-test.bmp";
    std::string error;
    assert(surface.write_bmp(path, &error));
    std::ifstream input(path, std::ios::binary);
    char signature[2]{};
    input.read(signature, 2);
    assert(signature[0] == 'B' && signature[1] == 'M');
    input.seekg(18);
    unsigned char dimensions[8]{};
    input.read(reinterpret_cast<char*>(dimensions), 8);
    assert(dimensions[0] == 32 && dimensions[4] == 24);
    input.close();
    std::remove(path.c_str());

    bool rejected = false;
    try { paint::SoftwareSurface huge(20000, 20000); }
    catch (const std::invalid_argument&) { rejected = true; }
    assert(rejected);

    std::cout << "BrowserDirector software paint tests passed\n";
}
