#include "browserdirector/css/style.hpp"
#include "browserdirector/css/selector.hpp"
#include <algorithm>
#include <cctype>
#include <tuple>
namespace browserdirector::css {
namespace {
bool inherited(const std::string& p){return p=="color"||p=="font-family"||p=="font-size"||p=="font-style"||p=="font-weight"||p=="line-height"||p=="text-align"||p=="text-decoration"||p=="visibility"||p=="white-space";}
std::string trim(std::string s){auto a=s.find_first_not_of(" \t\r\n");if(a==s.npos)return {};auto b=s.find_last_not_of(" \t\r\n");return s.substr(a,b-a+1);}
void walk(const html::Node& node,const std::vector<StyleSheet>& sheets,const ComputedStyle* parent,std::vector<StyledNode>& out){
 if(node.type==html::NodeType::Element){
  ComputedStyle style;if(parent)for(const auto& [k,v]:*parent)if(inherited(k))style[k]=v;
  if(node.name=="body"){style["display"]="block";style["margin"]="8px";}
  if(node.name=="div"||node.name=="p"||node.name=="h1"||node.name=="h2"||node.name=="h3"||node.name=="ul"||node.name=="ol"||node.name=="li")style["display"]="block";
  if(node.name=="span"||node.name=="a"||node.name=="b"||node.name=="i"||node.name=="em"||node.name=="strong")style["display"]="inline";
  if(node.name=="a")style["color"]="#0000ee";
  if(node.name=="b"||node.name=="strong")style["font-weight"]="bold";
  if(node.name=="i"||node.name=="em")style["font-style"]="italic";
  struct Winner{Specificity spec;std::size_t order;bool important;std::string value;};std::unordered_map<std::string,Winner> winners;
  std::size_t order=0;
  auto apply=[&](const std::string& key,const std::string& value,bool important,Specificity spec,std::size_t source_order){auto it=winners.find(key);auto candidate=std::tuple{important,spec.ids,spec.classes,spec.types,source_order};if(it==winners.end()||candidate>std::tuple{it->second.important,it->second.spec.ids,it->second.spec.classes,it->second.spec.types,it->second.order})winners[key]={spec,source_order,important,value};};
  for(const auto& sheet:sheets)for(const auto& rule:sheet.rules){if(matches_selector(node,rule.selector)){auto spec=selector_specificity(rule.selector);for(const auto& d:rule.declarations)apply(d.property,d.value,d.important,spec,order);}++order;}
  for(const auto& [key,w]:winners)style[key]=w.value;
  const auto inline_style=node.attribute("style");std::size_t p=0;
  while(p<inline_style.size()){auto e=inline_style.find(';',p);if(e==std::string::npos)e=inline_style.size();auto c=inline_style.find(':',p);if(c<e){auto key=trim(inline_style.substr(p,c-p));auto value=trim(inline_style.substr(c+1,e-c-1));bool important=false;auto bang=value.rfind("!important");if(bang!=std::string::npos){important=true;value=trim(value.substr(0,bang));}if(!key.empty()&&!value.empty())apply(key,value,important,{1000,0,0},order+1);}p=e+1;}
  for(const auto& [k,w]:winners)style[k]=w.value;
  out.push_back({&node,style});for(const auto& child:node.children)walk(*child,sheets,&style,out);
 }else for(const auto& child:node.children)walk(*child,sheets,parent,out);
}
}
std::vector<StyledNode> StyleEngine::compute(const html::Node& document,const std::vector<StyleSheet>& sheets) const{std::vector<StyledNode> result;walk(document,sheets,nullptr,result);return result;}
}