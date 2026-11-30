#pragma once
#include "browserdirector/css/stylesheet.hpp"
#include "browserdirector/html/dom.hpp"
#include <string>
#include <unordered_map>
#include <vector>
namespace browserdirector::css {
using ComputedStyle = std::unordered_map<std::string,std::string>;
struct StyledNode { const html::Node* node{nullptr}; ComputedStyle properties; };
class StyleEngine { public: [[nodiscard]] std::vector<StyledNode> compute(const html::Node& document,const std::vector<StyleSheet>& sheets) const; };
}