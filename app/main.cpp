#include "browserdirector/engine.hpp"
#include "browserdirector/resource_loader.hpp"
#include "browserdirector/url.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
namespace {
int load_remote(const std::string& address) {
 const browserdirector::ResourceLoader loader;const auto page=loader.load(address);
 if(!page.error.empty()){std::cerr<<"Could not load page: "<<page.error<<'\n';return 1;}
 std::cout<<(page.title.empty()?"(untitled)":page.title)<<" ["<<page.status_code<<"]\n";
 if(!page.final_url.empty())std::cout<<page.final_url<<"\n";
 std::cout<<"\n"<<page.text<<"\n";
 std::cout<<"\nStylesheets applied: "<<page.stylesheet_count<<"\n";
 std::size_t shown=0;
 for(const auto& element:page.styled_elements){if(element.properties.empty()||shown>=12)continue;++shown;std::cout<<"  "<<element.tag;if(!element.id.empty())std::cout<<"#"<<element.id;if(!element.classes.empty())std::cout<<"."<<element.classes;std::cout<<" {";for(const auto& [name,value]:element.properties)std::cout<<" "<<name<<": "<<value<<";";std::cout<<" }\n";}
 std::cout<<"\nLayout (1024px viewport; estimated text metrics): "<<page.document_height<<"px document height\n";
 std::cout<<"Text layout: "<<page.text_lines.size()<<" line boxes\n";\n std::size_t text_lines_shown=0;\n for(const auto& line:page.text_lines){if(text_lines_shown++>=8)break;std::cout<<"  line ("<<line.x<<","<<line.y<<") width="<<line.width<<" : "<<line.text<<"\\n";}\n std::size_t layout_shown=0;
 for(const auto& box:page.layout_boxes){
  if(layout_shown++>=12)break;
  std::cout<<"  "<<box.tag;
  if(!box.id.empty())std::cout<<"#"<<box.id;
  if(!box.classes.empty())std::cout<<"."<<box.classes;
  std::cout<<" content=("<<box.content.x<<","<<box.content.y<<") "
           <<box.content.width<<"x"<<box.content.height
           <<" border-box="<<box.border_box.width<<"x"<<box.border_box.height<<"\n";
 }
 if(!page.links.empty()){std::cout<<"\nLinks:\n";for(const auto& link:page.links)std::cout<<" - "<<link.text<<" -> "<<link.url<<'\n';}
 return page.loaded()?0:1;
}
}
int main(int argc,char** argv){
 if(argc!=2){std::cerr<<"Usage: browserdirector <http(s)://url | local-html-file>\n";return 2;}
 const std::string input_name=argv[1];const auto url=browserdirector::parse_url(input_name);
 if(url.valid()){if(!url.is_http()){std::cerr<<"Only HTTP and HTTPS URLs are supported.\n";return 2;}return load_remote(input_name);}
 std::ifstream input(input_name,std::ios::binary);if(!input){std::cerr<<"Could not open: "<<input_name<<'\n';return 1;}
 const std::string html((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
 const browserdirector::Engine engine;const auto document=engine.parse_html(html);
 std::cout<<(document.title.empty()?"(untitled)":document.title)<<"\n\n"<<document.text<<"\n";
 for(const auto& link:document.links)std::cout<<" - "<<link.text<<" -> "<<link.href<<'\n';
 return 0;
}