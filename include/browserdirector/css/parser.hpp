#pragma once
#include "browserdirector/css/stylesheet.hpp"
#include <string_view>
namespace browserdirector::css { class Parser { public: [[nodiscard]] StyleSheet parse(std::string_view source) const; }; }