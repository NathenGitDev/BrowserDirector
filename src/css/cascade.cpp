#include "browserdirector/css/style.hpp"
#include "browserdirector/css/selector.hpp"
#include <algorithm>
#include <cctype>
#include <tuple>
#include <cstdlib>
#include <cmath>
namespace browserdirector::css {
namespace {
bool inherited(const std::string& p){return p=="color"||p=="direction"||p=="font-family"||p=="font-size"||p=="font-style"||p=="font-weight"||p=="line-height"||p=="text-align"||p=="text-decoration"||p=="visibility"||p=="white-space";}
std::string trim(std::string s){auto a=s.find_first_not_of(" \t\r\n");if(a==s.npos)return {};auto b=s.find_last_not_of(" \t\r\n");return s.substr(a,b-a+1);}
double parent_font_size(const ComputedStyle* parent) {
 if(!parent)return 16.0;
 const auto found=parent->find("font-size");
 if(found==parent->end())return 16.0;
 char* end=nullptr;const double value=std::strtod(found->second.c_str(),&end);
 return end!=found->second.c_str()&&std::isfinite(value)&&value>0.0?value:16.0;
}
std::string computed_font_size(const std::string& raw,double parent_size) {
 const auto value=trim(raw);
 if(value=="xx-small")return "9px";
 if(value=="x-small")return "10px";
 if(value=="small")return "13px";
 if(value=="medium")return "16px";
 if(value=="large")return "18px";
 if(value=="x-large")return "24px";
 if(value=="xx-large")return "32px";
 if(value=="smaller")return std::to_string(parent_size*0.8)+"px";
 if(value=="larger")return std::to_string(parent_size*1.2)+"px";
 char* end=nullptr;const double amount=std::strtod(value.c_str(),&end);
 if(end==value.c_str()||!std::isfinite(amount)||amount<0.0)return raw;
 const std::string unit(end);
 double pixels=amount;
 if(unit=="em"||unit=="%")pixels=amount*(unit=="em"?parent_size:parent_size/100.0);
 else if(unit=="rem")pixels=amount*16.0;
 else if(unit=="pt")pixels=amount*96.0/72.0;
 else if(unit=="pc")pixels=amount*16.0;
 else if(unit=="in")pixels=amount*96.0;
 else if(unit=="cm")pixels=amount*96.0/2.54;
 else if(unit=="mm")pixels=amount*96.0/25.4;
 else if(unit=="px"||unit.empty()){}
 else return raw;
 return std::to_string(pixels)+"px";
}
void walk(const html::Node& node,const std::vector<StyleSheet>& sheets,const ComputedStyle* parent,std::vector<StyledNode>& out){
 if(node.type==html::NodeType::Element){
  ComputedStyle style;if(parent)for(const auto& [k,v]:*parent)if(inherited(k))style[k]=v;
  if(node.name=="html"||node.name=="body"||node.name=="div"||node.name=="p"||node.name=="section"||node.name=="article"||node.name=="header"||node.name=="footer"||node.name=="main"||node.name=="h1"||node.name=="h2"||node.name=="h3"||node.name=="h4"||node.name=="h5"||node.name=="h6"||node.name=="ul"||node.name=="ol"||node.name=="li"||node.name=="blockquote"||node.name=="pre"||node.name=="hr")style["display"]="block";
  if(node.name=="body")style["margin"]="8px";
  if(node.name=="p")style["margin"]="16px 0";
  if(node.name=="h1"){style["font-size"]="32px";style["font-weight"]="bold";style["margin"]="21px 0";}
  if(node.name=="h2"){style["font-size"]="24px";style["font-weight"]="bold";style["margin"]="20px 0";}
  if(node.name=="h3"){style["font-size"]="19px";style["font-weight"]="bold";style["margin"]="18px 0";}
  if(node.name=="h4"){style["font-size"]="16px";style["font-weight"]="bold";style["margin"]="21px 0";}
  if(node.name=="h5"){style["font-size"]="13px";style["font-weight"]="bold";style["margin"]="22px 0";}
  if(node.name=="h6"){style["font-size"]="11px";style["font-weight"]="bold";style["margin"]="24px 0";}
  if(node.name=="ul"||node.name=="ol"){style["margin"]="16px 0";style["padding-left"]="40px";}
  if(node.name=="li")style["display"]="list-item";
  if(node.name=="blockquote")style["margin"]="16px 40px";
  if(node.name=="pre"){style["font-family"]="monospace";style["white-space"]="pre";}
  if(node.name=="code"||node.name=="kbd"||node.name=="samp")style["font-family"]="monospace";
  if(node.name=="span"||node.name=="a"||node.name=="b"||node.name=="i"||node.name=="em"||node.name=="strong"||node.name=="code"||node.name=="small")style["display"]="inline";
  if(node.name=="a"){style["color"]="#0000ee";style["text-decoration"]="underline";}
  if(node.name=="b"||node.name=="strong")style["font-weight"]="bold";
  if(node.name=="i"||node.name=="em")style["font-style"]="italic";
  if(node.name=="small")style["font-size"]="13px";
  if(node.name=="head"||node.name=="title"||node.name=="style"||node.name=="script"||node.name=="meta"||node.name=="link")style["display"]="none";
  struct Winner{Specificity spec;std::size_t order;bool important;std::string value;};std::unordered_map<std::string,Winner> winners;
  std::size_t order=0;
  auto apply=[&](const std::string& key,const std::string& value,bool important,Specificity spec,std::size_t source_order){auto it=winners.find(key);auto candidate=std::tuple{important,spec.ids,spec.classes,spec.types,source_order};if(it==winners.end()||candidate>std::tuple{it->second.important,it->second.spec.ids,it->second.spec.classes,it->second.spec.types,it->second.order})winners[key]={spec,source_order,important,value};};
  for(const auto& sheet:sheets)for(const auto& rule:sheet.rules){if(matches_selector(node,rule.selector)){auto spec=matching_selector_specificity(node,rule.selector);for(const auto& d:rule.declarations)apply(d.property,d.value,d.important,spec,order);}++order;}
  for(const auto& [key,w]:winners)style[key]=w.value;
  const auto inline_style=node.attribute("style");std::size_t p=0;
  while(p<inline_style.size()){auto e=inline_style.find(';',p);if(e==std::string::npos)e=inline_style.size();auto c=inline_style.find(':',p);if(c<e){auto key=trim(inline_style.substr(p,c-p));auto value=trim(inline_style.substr(c+1,e-c-1));bool important=false;auto bang=value.rfind("!important");if(bang!=std::string::npos){important=true;value=trim(value.substr(0,bang));}if(!key.empty()&&!value.empty())apply(key,value,important,{1000,0,0},order+1);}p=e+1;}
  for(const auto& [k,w]:winners)style[k]=w.value;
  const auto font_size_it=style.find("font-size");
  if(font_size_it!=style.end())font_size_it->second=computed_font_size(font_size_it->second,parent_font_size(parent));
  out.push_back({&node,style});for(const auto& child:node.children)walk(*child,sheets,&style,out);
 }else for(const auto& child:node.children)walk(*child,sheets,parent,out);
}
}
std::vector<StyledNode> StyleEngine::compute(const html::Node& document,const std::vector<StyleSheet>& sheets) const{std::vector<StyledNode> result;walk(document,sheets,nullptr,result);return result;}
}