#include "browserdirector/engine.hpp"

#include <algorithm>
#include <cctype>
#include <string>

namespace browserdirector {
namespace {

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

std::string decode_entities(std::string value) {
    const std::pair<std::string_view, std::string_view> entities[] = {
        {"&amp;", "&"}, {"&lt;", "<"}, {"&gt;", ">"},
        {"&quot;", "\""}, {"&#39;", "'"}, {"&nbsp;", " "}
    };
    for (const auto& [encoded, decoded] : entities) {
        std::size_t position = 0;
        while ((position = value.find(encoded, position)) != std::string::npos) {
            value.replace(position, encoded.size(), decoded);
            position += decoded.size();
        }
    }
    return value;
}

std::string attribute(std::string_view tag, std::string_view name) {
    const std::string source = lower(std::string(tag));
    const std::string key = lower(std::string(name));
    std::size_t position = source.find(key);
    while (position != std::string::npos) {
        const bool boundary = position == 0 ||
            std::isspace(static_cast<unsigned char>(source[position - 1]));
        std::size_t cursor = position + key.size();
        while (cursor < source.size() &&
               std::isspace(static_cast<unsigned char>(source[cursor]))) ++cursor;
        if (boundary && cursor < source.size() && source[cursor] == '=') {
            ++cursor;
            while (cursor < source.size() &&
                   std::isspace(static_cast<unsigned char>(source[cursor]))) ++cursor;
            if (cursor >= source.size()) return {};
            const char quote = source[cursor] == '"' || source[cursor] == '\''
                ? source[cursor++] : '\0';
            const std::size_t end = quote
                ? source.find(quote, cursor)
                : source.find_first_of(" \t\r\n>", cursor);
            return decode_entities(std::string(tag.substr(cursor,
                (end == std::string::npos ? tag.size() : end) - cursor)));
        }
        position = source.find(key, position + key.size());
    }
    return {};
}

} // namespace

Engine::Engine(EngineOptions options) : options_(options) {}

const EngineOptions& Engine::options() const noexcept {
    return options_;
}

Document Engine::parse_html(std::string_view html) const {
    Document document;
    if (html.size() > options_.maximum_document_bytes) return document;

    std::string visible;
    std::string link_text;
    std::string link_target;
    bool inside_anchor = false;
    bool inside_title = false;
    bool inside_hidden = false;

    for (std::size_t i = 0; i < html.size();) {
        if (html[i] == '<') {
            const auto end = html.find('>', i + 1);
            if (end == std::string_view::npos) break;
            const auto raw_tag = html.substr(i + 1, end - i - 1);
            const std::string tag = lower(std::string(raw_tag));
            const bool closing = !tag.empty() && tag.front() == '/';
            const std::string name = tag.substr(closing ? 1 : 0,
                tag.find_first_of(" \t\r\n/") == std::string::npos
                    ? std::string::npos
                    : tag.find_first_of(" \t\r\n/") - (closing ? 1 : 0));

            if (name == "script" || name == "style") {
                if (!closing) inside_hidden = true;
                else inside_hidden = false;
            } else if (name == "title") {
                inside_title = !closing;
            } else if (name == "a") {
                if (!closing) {
                    inside_anchor = true;
                    link_text.clear();
                    link_target = attribute(raw_tag, "href");
                } else if (inside_anchor) {
                    document.links.push_back({link_text, link_target});
                    inside_anchor = false;
                }
            } else if (!inside_hidden && (name == "p" || name == "br" ||
                       name == "div" || name == "h1" || name == "h2" ||
                       name == "h3" || name == "li" || name == "tr")) {
                visible += '\n';
            }
            i = end + 1;
        } else {
            const auto end = html.find('<', i);
            const auto count = (end == std::string_view::npos ? html.size() : end) - i;
            if (!inside_hidden) {
                std::string chunk = decode_entities(std::string(html.substr(i, count)));
                if (inside_title) document.title += chunk;
                else {
                    visible += chunk;
                    if (inside_anchor) link_text += chunk;
                }
            }
            i += count;
        }
    }

    bool previous_space = false;
    for (char ch : visible) {
        const bool whitespace = std::isspace(static_cast<unsigned char>(ch));
        if (whitespace) {
            if (!previous_space) document.text += (ch == '\n' ? '\n' : ' ');
        } else {
            document.text += ch;
        }
        previous_space = whitespace;
    }
    document.title = decode_entities(document.title);
    return document;
}

} // namespace browserdirector
