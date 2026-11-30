#include "browserdirector/html/parser.hpp"
#include "browserdirector/url.hpp"
#include "browserdirector/network/http.hpp"
#include "browserdirector/resource_loader.hpp"
#include "browserdirector/css/parser.hpp"
#include "browserdirector/css/selector.hpp"
#include "browserdirector/css/style.hpp"
#include <cassert>
#include <iostream>
int main(){
 using namespace browserdirector;using namespace browserdirector::html;
 Parser parser;auto doc=parser.parse("<html><title>Old Web</title><body><div id='main' class='panel'><p class='intro'>Hello <b>world</b></p><a href='/next'>page</a></div></body></html>");
 const Node* title=doc->first_element("title");assert(title&&title->text_content()=="Old Web");
 const Node* anchor=doc->first_element("a");assert(anchor&&anchor->attribute("href")=="/next"&&anchor->text_content()=="page");
 const auto base=parse_url("http://example.com/archive/index.html");assert(base.valid()&&base.is_http());
 assert(resolve_url(base,"../images/logo.gif").serialize()=="http://example.com/images/logo.gif");
 assert(resolve_url(base,"/news").request_target()=="/news");
 network::HttpResponse response;response.headers.push_back({"Content-Type","text/html; charset=utf-8"});response.status_code=200;assert(response.header("content-type")=="text/html; charset=utf-8"&&response.successful());
 const ResourceLoader loader;const auto invalid_page=loader.load("not-a-url");assert(!invalid_page.error.empty());
 css::Parser css_parser;auto sheet=css_parser.parse("#main { color: navy; } .intro { font-weight: bold; margin: 2px; } div p { color: red; }");
 assert(sheet.rules.size()==3);const Node* div=doc->first_element("div");const Node* p=doc->first_element("p");
 assert(div&&p&&css::matches_selector(*div,"#main.panel")&&css::matches_selector(*p,"div p"));
 assert(css::selector_specificity("#main.panel").ids==1);
 css::StyleEngine styles;auto computed=styles.compute(*doc,{sheet});bool found=false;
 for(const auto& item:computed)if(item.node==p){found=true;assert(item.properties.at("color")=="red");assert(item.properties.at("font-weight")=="bold");}
 assert(found);
 std::cout<<"BrowserDirector tests passed\\n";
}