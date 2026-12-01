#include "browserdirector/html/entities.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace browserdirector::html {
namespace {
void append_utf8(std::string& out, std::uint32_t cp) {
    if (cp == 0 || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) cp = 0xFFFD;
    if (cp <= 0x7F) out.push_back(static_cast<char>(cp));
    else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}
struct Named { std::string_view name; std::uint32_t value; };
constexpr std::array named = {
    Named{"amp",38}, {"lt",60}, {"gt",62}, {"quot",34}, {"apos",39},
    {"nbsp",160}, {"copy",169}, {"reg",174}, {"trade",8482},
    {"hellip",8230}, {"mdash",8212}, {"ndash",8211}, {"lsquo",8216},
    {"rsquo",8217}, {"ldquo",8220}, {"rdquo",8221}, {"bull",8226},
    {"middot",183}, {"euro",8364}, {"pound",163}, {"yen",165},
    {"cent",162}, {"sect",167}, {"para",182}, {"times",215},
    {"divide",247}, {"plusmn",177}, {"laquo",171}, {"raquo",187},
    {"deg",176}, {"micro",181}, {"acute",180}, {"uml",168},
    {"Aacute",193}, {"aacute",225}, {"Eacute",201}, {"eacute",233},
    {"Iacute",205}, {"iacute",237}, {"Oacute",211}, {"oacute",243},
    {"Uacute",218}, {"uacute",250}, {"Ntilde",209}, {"ntilde",241},
    {"Ccedil",199}, {"ccedil",231}, {"Auml",196}, {"auml",228},
    {"Ouml",214}, {"ouml",246}, {"Uuml",220}, {"uuml",252},
    {"szlig",223}, {"aring",229}, {"Aring",197}, {"aelig",230},
    {"AElig",198}, {"oelig",339}, {"OElig",338}, {"frac12",189},
    {"frac14",188}, {"frac34",190}
};
int digit(char c, int base) {
    if (c >= '0' && c <= '9') return c - '0';
    if (base == 16 && c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (base == 16 && c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
}
std::string decode_character_references(std::string_view input) {
    std::string out;
    out.reserve(input.size());
    for (std::size_t i = 0; i < input.size();) {
        if (input[i] != '&' || i + 1 >= input.size()) {
            out.push_back(input[i++]); continue;
        }
        const std::size_t start = i++;
        if (input[i] == '#') {
            ++i;
            int base = 10;
            if (i < input.size() && (input[i] == 'x' || input[i] == 'X')) { base = 16; ++i; }
            const auto digits_begin = i;
            std::uint32_t value = 0;
            bool overflow = false;
            while (i < input.size()) {
                const int d = digit(input[i], base);
                if (d < 0) break;
                if (value > (0x10FFFFU - static_cast<unsigned>(d)) / static_cast<unsigned>(base))
                    overflow = true;
                else value = value * static_cast<unsigned>(base) + static_cast<unsigned>(d);
                ++i;
            }
            if (i == digits_begin) { out.append(input.substr(start, i - start)); continue; }
            if (i < input.size() && input[i] == ';') ++i;
            append_utf8(out, overflow ? 0xFFFD : value);
            continue;
        }
        const auto name_begin = i;
        while (i < input.size() && ((input[i] >= 'a' && input[i] <= 'z') ||
               (input[i] >= 'A' && input[i] <= 'Z') ||
               (input[i] >= '0' && input[i] <= '9'))) ++i;
        if (i == name_begin || i >= input.size() || input[i] != ';') {
            out.push_back('&'); i = start + 1; continue;
        }
        const auto name = input.substr(name_begin, i - name_begin);
        ++i;
        bool found = false;
        for (const auto& item : named) {
            if (item.name == name) { append_utf8(out, item.value); found = true; break; }
        }
        if (!found) out.append(input.substr(start, i - start));
    }
    return out;
}
} // namespace browserdirector::html
