#pragma once
#include <string>
#include <vector>
namespace browserdirector::css {
struct Declaration { std::string property; std::string value; bool important{false}; };
struct StyleRule { std::string selector; std::vector<Declaration> declarations; std::size_t source_order{0}; };
struct StyleSheet { std::vector<StyleRule> rules; };
}