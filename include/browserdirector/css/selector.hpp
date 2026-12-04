#pragma once
#include "browserdirector/html/dom.hpp"
#include <array>
#include <string_view>
namespace browserdirector::css {
struct Specificity { int ids{0}; int classes{0}; int types{0}; friend bool operator<(const Specificity& a,const Specificity& b) { return std::array{a.ids,a.classes,a.types}<std::array{b.ids,b.classes,b.types}; } };
[[nodiscard]] Specificity selector_specificity(std::string_view selector);\n[[nodiscard]] Specificity matching_selector_specificity(const html::Node& node, std::string_view selector);
[[nodiscard]] bool matches_selector(const html::Node& node,std::string_view selector);
}