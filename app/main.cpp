#include "browserdirector/engine.hpp"

#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: browserdirector <local-html-file>\n";
        return 2;
    }

    std::ifstream input(argv[1], std::ios::binary);
    if (!input) {
        std::cerr << "Could not open: " << argv[1] << '\n';
        return 1;
    }

    const std::string html((std::istreambuf_iterator<char>(input)),
                           std::istreambuf_iterator<char>());
    const browserdirector::Engine engine;
    const auto document = engine.parse_html(html);

    std::cout << (document.title.empty() ? "(untitled)" : document.title)
              << "\n\n" << document.text << "\n";

    if (!document.links.empty()) {
        std::cout << "\nLinks:\n";
        for (const auto& link : document.links) {
            std::cout << " - " << link.text << " -> " << link.href << '\n';
        }
    }
    return 0;
}
