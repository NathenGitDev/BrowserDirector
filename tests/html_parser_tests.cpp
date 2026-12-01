#include "browserdirector/html/parser.hpp"
#include "browserdirector/url.hpp"
#include "browserdirector/network/http.hpp"
#include "browserdirector/resource_loader.hpp"
#include "browserdirector/css/parser.hpp"
#include "browserdirector/css/selector.hpp"
#include "browserdirector/css/style.hpp"
#include "browserdirector/css/tokenizer.hpp"
#include "browserdirector/layout/layout.hpp"
#include <cassert>
#include <iostream>
int main(){
 using namespace browserdirector;using namespace browserdirector::html;
 Parser parser;auto doc=parser.parse("<html><title>Old Web</title><body><div id='main' class='panel'><p class='intro'>Hello <b style='color: green'>world</b></p><a href='/next'>page</a></div></body></html>");
 const Node* title=doc->first_element("title");assert(title&&title->text_content()=="Old Web");
 const Node* anchor=doc->first_element("a");assert(anchor&&anchor->attribute("href")=="/next"&&anchor->text_content()=="page");
 const auto base=parse_url("http://example.com/archive/index.html");assert(base.valid()&&base.is_http());
 assert(resolve_url(base,"../images/logo.gif").serialize()=="http://example.com/images/logo.gif");
 assert(resolve_url(base,"/news").request_target()=="/news");
 network::HttpResponse response;response.headers.push_back({"Content-Type","text/html; charset=utf-8"});response.status_code=200;assert(response.header("content-type")=="text/html; charset=utf-8"&&response.successful());
 const ResourceLoader loader;const auto invalid_page=loader.load("not-a-url");assert(!invalid_page.error.empty());
 css::Tokenizer tokenizer("font-size: 12px; content: 'retro'; color: #123456;");
 const auto tokens=tokenizer.tokenize();bool saw_dimension=false,saw_string=false;for(const auto& token:tokens){saw_dimension|=token.type==css::TokenType::Dimension;saw_string|=token.type==css::TokenType::String;}assert(saw_dimension&&saw_string);
 css::Parser css_parser;auto sheet=css_parser.parse("#main { color: navy; } .intro { font-weight: bold; margin: 2px; } div p { color: red; } b { color: blue !important; }");
 assert(sheet.rules.size()==4);const Node* div=doc->first_element("div");const Node* p=doc->first_element("p");const Node* bold=doc->first_element("b");
 assert(div&&p&&bold&&css::matches_selector(*div,"#main.panel")&&css::matches_selector(*p,"div p")&&css::matches_selector(*p,"div > p"));
 assert(css::selector_specificity("#main.panel").ids==1);
 css::StyleEngine styles;auto computed=styles.compute(*doc,{sheet});bool found=false,important_found=false;
 for(const auto& item:computed){if(item.node==p){found=true;assert(item.properties.at("color")=="red");assert(item.properties.at("font-weight")=="bold");}if(item.node==bold){important_found=true;assert(item.properties.at("color")=="blue");}}
 
 assert(found&&important_found);
 css::Parser layout_css_parser;
 auto layout_sheet=layout_css_parser.parse("div { width: 200px; margin: 5px; padding: 10px; border: 2px solid black; }");
 const auto layout_styles=styles.compute(*doc,{layout_sheet});
 layout::LayoutEngine layout_engine;
 const auto layout_result=layout_engine.layout(*doc,layout_styles,1024.0);
 assert(layout_result.viewport_width==1024.0&&!layout_result.boxes.empty());
 bool measured_div=false;
 for(const auto& box:layout_result.boxes) if(box.node==div) {
  measured_div=true;
  assert(box.content.width==200.0);
  assert(box.border_box.width==224.0);
  assert(box.margin.left==5.0);
  assert(box.padding.left==10.0);
  assert(box.border.left==2.0);
 }

 assert(measured_div&&layout_result.document_height>0.0);
 assert(!layout_result.lines.empty()&&!layout_result.text_fragments.empty());
 bool saw_hello=false,saw_world=false;
 for(const auto& fragment:layout_result.text_fragments){saw_hello|=fragment.text=="Hello";saw_world|=fragment.text=="world";}
 assert(saw_hello&&saw_world);
 auto default_doc=parser.parse("<html><head><title>Hidden</title></head><body><h1>Heading</h1><p>Paragraph</p></body></html>");
 const auto default_styles=styles.compute(*default_doc,{});
 const Node* heading=default_doc->first_element("h1");
 const Node* paragraph=default_doc->first_element("p");
 bool heading_default=false,paragraph_default=false,head_hidden=false;
 for(const auto& item:default_styles){
  if(item.node==heading){heading_default=true;assert(item.properties.at("font-size")=="32px");assert(item.properties.at("font-weight")=="bold");}
  if(item.node==paragraph){paragraph_default=true;assert(item.properties.at("margin")=="16px 0");}
  if(item.node->name=="head")head_hidden=item.properties.at("display")=="none";
 }
 assert(heading_default&&paragraph_default&&head_hidden);
 auto wrapping_doc=parser.parse("<div style='width: 40px'>one two three four</div>");
 const auto wrapping_styles=styles.compute(*wrapping_doc,{});
 const auto wrapping_result=layout_engine.layout(*wrapping_doc,wrapping_styles,100.0);

 assert(wrapping_result.lines.size()>=2);
 auto inline_doc=parser.parse("<div style='width: 100px'>one<b>two</b><br>three</div>");
 const auto inline_styles=styles.compute(*inline_doc,{});
 const auto inline_result=layout_engine.layout(*inline_doc,inline_styles,120.0);
 assert(inline_result.lines.size()>=2);
 assert(inline_result.lines.front().fragment_count==2);
 const auto first_fragment=inline_result.text_fragments[inline_result.lines.front().first_fragment];
 const auto second_fragment=inline_result.text_fragments[inline_result.lines.front().first_fragment+1];
 assert(first_fragment.text=="one"&&second_fragment.text=="two");
 assert(second_fragment.bounds.x==first_fragment.bounds.x+first_fragment.bounds.width);


 std::cout<<"BrowserDirector tests passed\n";
}