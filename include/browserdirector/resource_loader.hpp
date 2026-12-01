#pragma once
#include "browserdirector/network/http.hpp"
#include "browserdirector/css/style.hpp"\n#include "browserdirector/layout/layout.hpp"
#include <string>
#include <unordered_map>
#include <vector>
namespace browserdirector {
struct LoadedLink { std::string text; std::string url; };
struct LoadedElementStyle { std::string tag; std::string id; std::string classes; css::ComputedStyle properties; };
struct LoadedElementLayout { std::string tag; std::string id; std::string classes; layout::Rect content; layout::Rect border_box; };\nstruct LoadedPage {
 std::string requested_url,final_url,title,text,content_type,error;
 long status_code{0};
 std::vector<LoadedLink> links;
 std::size_t stylesheet_count{0};
 std::vector<LoadedElementStyle> styled_elements;\n double document_height{0};\n std::vector<LoadedElementLayout> layout_boxes;
 [[nodiscard]] bool loaded() const noexcept { return error.empty() && status_code>=200 && status_code<400; }
};
class ResourceLoader {
public: explicit ResourceLoader(network::HttpRequest request = {});
 [[nodiscard]] LoadedPage load(const std::string& address) const;
private: network::HttpRequest request_;
};
}