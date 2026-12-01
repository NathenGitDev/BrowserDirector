#include "browserdirector/resource_loader.hpp"
#include "browserdirector/css/parser.hpp"
#include "browserdirector/css/style.hpp"
#include "browserdirector/html/parser.hpp"
#include "browserdirector/layout/layout.hpp"
#include "browserdirector/url.hpp"
#include <algorithm>
#include <cctype>
#include <utility>
namespace browserdirector {
namespace {
void collect_text(const html::Node& node,std::string& output){if(node.type==html::NodeType::Text){output+=node.data;output+=' ';return;}if(node.type==html::NodeType::Element&&(node.name=="script"||node.name=="style"||node.name=="head"))return;for(const auto& child:node.children)collect_text(*child,output);}
void collect_links(const html::Node& node,const Url& base,std::vector<LoadedLink>& links){if(node.type==html::NodeType::Element&&node.name=="a"){const auto href=node.attribute("href");if(!href.empty()){const auto target=resolve_url(base,href);links.push_back({node.text_content(),target.valid()?target.serialize():href});}}for(const auto& child:node.children)collect_links(*child,base,links);}
void collect_styles(const html::Node& node,std::vector<std::string>& inline_sheets,std::vector<std::string>& external_sheets){if(node.type==html::NodeType::Element&&node.name=="style")inline_sheets.push_back(node.text_content());if(node.type==html::NodeType::Element&&node.name=="link"){auto rel=node.attribute("rel");std::transform(rel.begin(),rel.end(),rel.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});if(rel.find("stylesheet")!=std::string::npos){auto href=node.attribute("href");if(!href.empty())external_sheets.push_back(href);}}for(const auto& child:node.children)collect_styles(*child,inline_sheets,external_sheets);}
std::string compact_whitespace(std::string value){std::string result;bool pending=false;for(unsigned char c:value){if(std::isspace(c))pending=!result.empty();else{if(pending)result+=' ';result+=static_cast<char>(c);pending=false;}}return result;}
}
ResourceLoader::ResourceLoader(network::HttpRequest request):request_(std::move(request)){}
LoadedPage ResourceLoader::load(const std::string& address) const {
 LoadedPage page;page.requested_url=address;auto request=request_;request.url=parse_url(address);
 if(!request.url.valid()||!request.url.is_http()){page.error="Enter a valid absolute http:// or https:// URL.";return page;}
 network::HttpClient client;const auto response=client.get(request);page.status_code=response.status_code;page.final_url=response.effective_url;page.content_type=response.header("content-type");page.error=response.error;
 if(!page.error.empty()||response.body.empty()){if(page.error.empty())page.error="The server returned an empty response.";return page;}
 html::Parser html_parser({request.maximum_body_bytes,250000});auto document=html_parser.parse(response.body);
 if(const auto* title=document->first_element("title"))page.title=compact_whitespace(title->text_content());
 std::string raw_text;collect_text(*document,raw_text);page.text=compact_whitespace(std::move(raw_text));
 const auto base=parse_url(page.final_url.empty()?address:page.final_url);collect_links(*document,base,page.links);
 std::vector<std::string> inline_sheets,external_sheets;collect_styles(*document,inline_sheets,external_sheets);
 std::vector<css::StyleSheet> sheets;css::Parser css_parser;
 for(const auto& source:inline_sheets)sheets.push_back(css_parser.parse(source));
 std::size_t fetched=0;
 for(const auto& href:external_sheets){if(fetched++>=16)break;const auto target=resolve_url(base,href);if(!target.valid()||!target.is_http())continue;auto css_request=request;css_request.url=target;css_request.maximum_body_bytes=std::min<std::size_t>(css_request.maximum_body_bytes,1024U*1024U);const auto css_response=client.get(css_request);if(css_response.error.empty()&&!css_response.body.empty())sheets.push_back(css_parser.parse(css_response.body));}
 page.stylesheet_count=sheets.size();
 const css::StyleEngine style_engine;const auto computed=style_engine.compute(*document,sheets);for(const auto& styled:computed){if(!styled.node||styled.node->type!=html::NodeType::Element)continue;page.styled_elements.push_back({styled.node->name,styled.node->attribute("id"),styled.node->attribute("class"),styled.properties});}
 const layout::LayoutEngine layout_engine;const auto layout_result=layout_engine.layout(*document,computed,1024.0);page.document_height=layout_result.document_height;for(const auto& box:layout_result.boxes){if(!box.node)continue;page.layout_boxes.push_back({box.node->name,box.node->attribute("id"),box.node->attribute("class"),box.content,box.border_box});}for(const auto& line:layout_result.lines){LoadedTextLine output;output.x=line.bounds.x;output.y=line.bounds.y;output.width=line.bounds.width;output.height=line.bounds.height;for(std::size_t i=0;i<line.fragment_count;++i){const auto index=line.first_fragment+i;if(index>=layout_result.text_fragments.size())break;if(!output.text.empty())output.text+=" ";output.text+=layout_result.text_fragments[index].text;}page.text_lines.push_back(std::move(output));}
 return page;
}
} // namespace browserdirector