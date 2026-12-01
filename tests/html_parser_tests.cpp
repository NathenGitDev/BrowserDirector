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
 auto sizing_doc=parser.parse("<div id='parent' style='width: 300px'><div id='center' style='width: 200px; max-width: 100px; margin-left: auto; margin-right: auto; height: 10px; min-height: 30px; max-height: 20px'></div><div id='border' style='box-sizing: border-box; width: 100px; padding: 10px; border: 2px solid black'></div><div id='percent' style='width: 50%'></div><div id='minmax' style='width: 200px; min-width: 150px; max-width: 100px; margin: auto'></div><div id='sides' style='width: 100px; margin-left: 7px; padding-left: 5px'></div><div id='responsive' style='max-width: 100px; margin: auto'></div></div>");
 const auto sizing_styles=styles.compute(*sizing_doc,{});
 const auto sizing_result=layout_engine.layout(*sizing_doc,sizing_styles,400.0);
 const Node* border_node=nullptr;
 const Node* percent_node=nullptr;
 const Node* minmax_node=nullptr;
 const Node* sides_node=nullptr;
 const Node* responsive_node=nullptr;
 for(const auto& child:sizing_doc->children) for(const auto& nested:child->children) {
  if(nested->attribute("id")=="border")border_node=nested.get();
  if(nested->attribute("id")=="percent")percent_node=nested.get();
  if(nested->attribute("id")=="minmax")minmax_node=nested.get();
  if(nested->attribute("id")=="sides")sides_node=nested.get();
  if(nested->attribute("id")=="responsive")responsive_node=nested.get();
 }
 const Node* centered_node=nullptr;
 for(const auto& child:sizing_doc->children) for(const auto& nested:child->children)
  if(nested->attribute("id")=="center")centered_node=nested.get();
 bool checked_center=false,checked_border=false,checked_percent=false,checked_minmax=false,checked_sides=false,checked_responsive=false;
 for(const auto& box:sizing_result.boxes) {
  if(box.node==centered_node){checked_center=true;assert(box.content.width==100.0);assert(box.margin.left==100.0&&box.margin.right==100.0);assert(box.content.height==30.0);}
  if(box.node==border_node){checked_border=true;assert(box.content.width==76.0);assert(box.border_box.width==100.0);}
  if(box.node==percent_node){checked_percent=true;assert(box.content.width==150.0);}
  if(box.node==minmax_node){checked_minmax=true;assert(box.content.width==150.0);assert(box.margin.left==75.0&&box.margin.right==75.0);}
  if(box.node==sides_node){checked_sides=true;assert(box.margin.left==7.0);assert(box.padding.left==5.0);}
  if(box.node==responsive_node){checked_responsive=true;assert(box.content.width==100.0);assert(box.margin.left==100.0&&box.margin.right==100.0);}
 }
 assert(checked_center&&checked_border&&checked_percent&&checked_minmax&&checked_sides&&checked_responsive);
 assert(!layout_engine.layout(*sizing_doc,sizing_styles,-20.0).boxes.empty());
 auto margin_doc=parser.parse("<div style='margin: 0'><p style='margin-top: 10px; margin-bottom: 20px; height: 10px'>first</p><p style='margin-top: 15px; height: 10px'>second</p></div>");
 const auto margin_styles=styles.compute(*margin_doc,{});
 const auto margin_result=layout_engine.layout(*margin_doc,margin_styles,300.0);
 const Node* first_paragraph=nullptr;
 const Node* second_paragraph=nullptr;
 for(const auto& child:margin_doc->children) for(const auto& nested:child->children) {
  if(nested->name=="p"&&!first_paragraph)first_paragraph=nested.get();
  else if(nested->name=="p")second_paragraph=nested.get();
 }
 bool checked_margin_collapse=false;
 for(const auto& box:margin_result.boxes) {
  if(box.node==second_paragraph){checked_margin_collapse=true;assert(box.border_box.y==40.0);}
 }
 assert(first_paragraph&&checked_margin_collapse);
 assert(margin_result.document_height==50.0);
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
 auto align_doc=parser.parse("<div style='width: 100px; text-align: center'>abc</div><div style='width: 100px; text-align: right'>xy</div>");
 const auto align_styles=styles.compute(*align_doc,{});
 const auto align_result=layout_engine.layout(*align_doc,align_styles,200.0);
 const Node* centered_text=nullptr;
 const Node* right_text=nullptr;
 for(const auto& item:align_styles) if(item.node->name=="div") {
  if(!centered_text) centered_text=item.node;
  else right_text=item.node;
 }
 double centered_x=-1.0,right_x=-1.0;
 for(const auto& fragment:align_result.text_fragments) {
  if(fragment.text=="abc")centered_x=fragment.bounds.x;
  if(fragment.text=="xy")right_x=fragment.bounds.x;
 }
 assert(centered_text&&right_text);
 assert(centered_x==38.0);
 assert(right_x==84.0);
 auto whitespace_doc=parser.parse("<pre>a  b\nc</pre><div style='width: 16px; white-space: nowrap'>one two</div>");
 const auto whitespace_styles=styles.compute(*whitespace_doc,{});
 const auto whitespace_result=layout_engine.layout(*whitespace_doc,whitespace_styles,200.0);
 bool preserved_spaces=false,preserved_newline=false,nowrap_single_line=false;
 for(const auto& fragment:whitespace_result.text_fragments) {
  preserved_spaces|=fragment.text=="a  b";
  preserved_newline|=fragment.text=="c";
 }
 const Node* nowrap_node=nullptr;
 for(const auto& item:whitespace_styles)
  if(item.node->name=="div")nowrap_node=item.node;
 for(const auto& line:whitespace_result.lines) {
  bool contains_nowrap=false;
  for(std::size_t i=line.first_fragment;i<line.first_fragment+line.fragment_count;i++)
   if(whitespace_result.text_fragments[i].text=="one"||
      whitespace_result.text_fragments[i].text=="two")contains_nowrap=true;
  if(contains_nowrap&&line.fragment_count==2)nowrap_single_line=true;
 }
 assert(preserved_spaces&&preserved_newline&&nowrap_single_line&&nowrap_node);
 auto unicode_doc=parser.parse("<div style='width: 8px'>你好</div>");
 const auto unicode_styles=styles.compute(*unicode_doc,{});
 const auto unicode_result=layout_engine.layout(*unicode_doc,unicode_styles,100.0);
 assert(unicode_result.lines.size()==2);
 assert(unicode_result.text_fragments.size()==2);
 assert(unicode_result.text_fragments[0].text=="你");
 assert(unicode_result.text_fragments[1].text=="好");
 assert(unicode_result.text_fragments[0].bounds.width==8.0);
 assert(unicode_result.text_fragments[1].bounds.width==8.0);
 auto preline_doc=parser.parse("<div style='white-space: pre-line'>a  b\nc</div>");
 const auto preline_styles=styles.compute(*preline_doc,{});
 const auto preline_result=layout_engine.layout(*preline_doc,preline_styles,100.0);
 assert(preline_result.lines.size()==2);
 assert(preline_result.text_fragments.size()==3);
 assert(preline_result.text_fragments[0].text=="a");
 assert(preline_result.text_fragments[1].text=="b");
 assert(preline_result.text_fragments[2].text=="c");
 auto trailing_pre_doc=parser.parse("<pre>a\n</pre>");
 const auto trailing_pre_styles=styles.compute(*trailing_pre_doc,{});
 const auto trailing_pre_result=layout_engine.layout(*trailing_pre_doc,trailing_pre_styles,100.0);
 assert(trailing_pre_result.lines.size()==2);
 assert(trailing_pre_result.lines[0].fragment_count==1);
 assert(trailing_pre_result.lines[1].fragment_count==0);
 auto trailing_preline_doc=parser.parse("<div style='white-space: pre-line'>a\n</div>");
 const auto trailing_preline_styles=styles.compute(*trailing_preline_doc,{});
 const auto trailing_preline_result=layout_engine.layout(*trailing_preline_doc,trailing_preline_styles,100.0);
 assert(trailing_preline_result.lines.size()==2);
 auto prewrap_doc=parser.parse("<div style='width: 16px; white-space: pre-wrap'>ab cd</div>");
 const auto prewrap_styles=styles.compute(*prewrap_doc,{});
 const auto prewrap_result=layout_engine.layout(*prewrap_doc,prewrap_styles,100.0);
 std::string prewrap_text;
 for(const auto& fragment:prewrap_result.text_fragments)prewrap_text+=fragment.text;
 assert(prewrap_text=="ab cd");
 assert(prewrap_result.lines.size()>=2);
 auto line_height_doc=parser.parse("<div style='line-height: 8px'>short</div><div style='line-height: 150%'>scaled</div><div style='line-height: 1.5'>unitless</div>");
 const auto line_height_styles=styles.compute(*line_height_doc,{});
 const auto line_height_result=layout_engine.layout(*line_height_doc,line_height_styles,200.0);
 bool checked_pixel_line_height=false,checked_percent_line_height=false,checked_unitless_line_height=false;
 for(const auto& fragment:line_height_result.text_fragments) {
  if(fragment.text=="short"){checked_pixel_line_height=true;assert(fragment.bounds.height==8.0);}
  if(fragment.text=="scaled"){checked_percent_line_height=true;assert(fragment.bounds.height==24.0);}
  if(fragment.text=="unitless"){checked_unitless_line_height=true;assert(fragment.bounds.height==24.0);}
 }
 assert(checked_pixel_line_height&&checked_percent_line_height&&checked_unitless_line_height);
 std::string malformed_utf8_html="<div>";
 malformed_utf8_html.push_back(static_cast<char>(0xF0));
 malformed_utf8_html.push_back('(');
 malformed_utf8_html.push_back(static_cast<char>(0x8C));
 malformed_utf8_html+="(</div>";
 auto malformed_utf8_doc=parser.parse(malformed_utf8_html);
 const auto malformed_utf8_styles=styles.compute(*malformed_utf8_doc,{});
 const auto malformed_utf8_result=layout_engine.layout(*malformed_utf8_doc,malformed_utf8_styles,100.0);
 assert(malformed_utf8_result.text_fragments.size()==1);
 assert(malformed_utf8_result.text_fragments[0].text=="\xEF\xBF\xBD(\xEF\xBF\xBD(");
 auto zero_width_doc=parser.parse("<div style='width: 0px'>x</div>");
 const auto zero_width_styles=styles.compute(*zero_width_doc,{});
 const auto zero_width_result=layout_engine.layout(*zero_width_doc,zero_width_styles,100.0);
 assert(!zero_width_result.boxes.empty());
 assert(zero_width_result.boxes.back().content.width==0.0);
 auto negative_margin_doc=parser.parse("<div style='margin: 0'><p style='margin-top: 0; margin-bottom: 20px; height: 10px'>first</p><p style='margin-top: -5px; margin-bottom: 0; height: 10px'>second</p></div>");
 const auto negative_margin_styles=styles.compute(*negative_margin_doc,{});
 const auto negative_margin_result=layout_engine.layout(*negative_margin_doc,negative_margin_styles,200.0);
 const Node* negative_second=nullptr;
 for(const auto& item:negative_margin_styles)
  if(item.node->name=="p"&&item.node->text_content()=="second")negative_second=item.node;
 bool negative_collapse_checked=false;
 for(const auto& box:negative_margin_result.boxes)
  if(box.node==negative_second){negative_collapse_checked=true;assert(box.border_box.y==25.0);}
 assert(negative_collapse_checked);


 std::cout<<"BrowserDirector tests passed\n";
}