#include "browserdirector/font/bidi.hpp"

#include <algorithm>
#include <cassert>
#include <iostream>

int main() {
    using browserdirector::font::BaseDirection;
    using browserdirector::font::BidiResolver;

    const auto latin = BidiResolver::resolve("Browser 123");
    assert(latin.resolved_direction == BaseDirection::LeftToRight);
    assert(latin.visual_to_logical.size() == 11);

    const auto hebrew = BidiResolver::resolve("\xD7\x90\xD7\x91\xD7\x92");
    assert(hebrew.resolved_direction == BaseDirection::RightToLeft);
    assert(hebrew.visual_to_logical.size() == 3);
    assert(hebrew.visual_to_logical[0] == 2);
    assert(hebrew.visual_to_logical[1] == 1);
    assert(hebrew.visual_to_logical[2] == 0);

    const auto mixed = BidiResolver::resolve("abc \xD7\x90\xD7\x91 123");
    assert(mixed.resolved_direction == BaseDirection::LeftToRight);
    assert(mixed.visual_to_logical.size() == 10);
    auto permutation = mixed.visual_to_logical;
    std::sort(permutation.begin(), permutation.end());
    for (std::size_t i = 0; i < permutation.size(); ++i)
        assert(permutation[i] == i);
    assert(*std::max_element(mixed.embedding_levels.begin(),
                             mixed.embedding_levels.end()) > 0);

    const auto forced_rtl = BidiResolver::resolve("abc", BaseDirection::RightToLeft);
    assert(forced_rtl.resolved_direction == BaseDirection::RightToLeft);

    const auto malformed = BidiResolver::resolve("\xF0\x28\x8C\x28");
    assert(malformed.visual_to_logical.size() == 4);

    std::cout << "BrowserDirector FriBidi paragraph analysis tests passed\n";
}
