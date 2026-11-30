#include "browserdirector/css/style.hpp"
#include "browserdirector/css/selector.hpp"
#include <algorithm>
#include <cctype>
#include <tuple>
namespace browserdirector::css {
namespace {
bool inherited(const std::string& p){return p=="color"||p=="font-family"||p=="font-size"||p=="font-style"||p=="font-weight"||p=="line-height"||p=="text-align"||p=="text-decoration"||p=="visibility"||p=="white-space";}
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
  for(const auto& sheet:sheets)for(const auto& rule:sheet.rules){if(matches_selector(node,rule.selector)){auto spec=selector_specificity(rule.selector);for(const auto& d:rule.declarations){auto it=winners.find(d.property);if(it==winners.end()||std::tuple{d.important,spec.ids,spec.classes,spec.types,order}>std::tuple{it->second.important,it->second.spec.ids,it->second.spec.classes,it->second.spec.types,it->second.order})winners[d.property]={spec,order,d.important,d.value};} }++order;}
  for(const auto& [k,w]:winners)style[k]=w.value;
  const auto inline_style=node.attribute("style");std::size_t p=0;while(p<inline_style.size()){auto e=inline_style.find(';',p);if(e==std::string::npos)e=inline_style.size();auto c=inline_style.find(':',p);if(c<e){auto key=inline_style.substr(p,c-p),value=inline_style.substr(c+1,e-c-1);auto a=key.find_first_not_of(" \\t"),b=key.find_last_not_of(" \\t");if(a!=std::string::npos){key=key.substr(a,b-a+1);a=value.find_first_not_of(" \\t");b=value.find_last_not_of(" \\t");if(a!=std::string::npos)style[key]=value.substr(a,b-a+1);}}p=e+1;}
  out.push_back({&node,style});for(const auto& child:node.children)walk(*child,sheets,&style,out);
 }else for(const auto& child:node.children)walk(*child,sheets,parent,out);
}
}
std::vector<StyledNode> StyleEngine::compute(const html::Node& document,const std::vector<StyleSheet>& sheets) const{std::vector<StyledNode> result;walk(document,sheets,nullptr,result);return result;}
}