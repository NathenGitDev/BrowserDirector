#include "browserdirector/css/selector.hpp"
#include <cctype>
#include <string>
#include <vector>
namespace browserdirector::css {
namespace {
std::string trim(std::string s){auto a=s.find_first_not_of(" \t\r\n");if(a==s.npos)return {};auto b=s.find_last_not_of(" \t\r\n");return s.substr(a,b-a+1);}
std::vector<std::string> split_chain(const std::string& s){std::vector<std::string> v;std::string part;int bracket=0;auto flush=[&]{if(!part.empty()){v.push_back(part);part.clear();}};for(char c:s){if(c=='[')++bracket;if(c==']')--bracket;if(bracket==0&&c=='>'){flush();v.push_back(">");}else if(bracket==0&&std::isspace(static_cast<unsigned char>(c)))flush();else part+=c;}flush();return v;}
bool has_class(const html::Node& n,const std::string& c){std::string s=n.attribute("class");std::size_t p=0;while(p<s.size()){auto e=s.find_first_of(" \t\r\n",p);if(s.substr(p,e==s.npos?s.size()-p:e-p)==c)return true;if(e==s.npos)break;p=e+1;}return false;}
bool compound(const html::Node& n,const std::string& s){
 if(n.type!=html::NodeType::Element)return false;std::size_t i=0;
 if(i<s.size()&&s[i]=='*')++i;else if(i<s.size()&&(std::isalpha(static_cast<unsigned char>(s[i]))||s[i]=='_')){std::size_t b=i++;while(i<s.size()&&(std::isalnum(static_cast<unsigned char>(s[i]))||s[i]=='-'||s[i]=='_'))++i;if(n.name!=s.substr(b,i-b))return false;}
 while(i<s.size()){
  char c=s[i++];
  if(c=='#'||c=='.'){std::size_t b=i;while(i<s.size()&&(std::isalnum(static_cast<unsigned char>(s[i]))||s[i]=='-'||s[i]=='_'))++i;auto v=s.substr(b,i-b);if(v.empty())return false;if(c=='#'&&n.attribute("id")!=v)return false;if(c=='.'&&!has_class(n,v))return false;}
  else if(c=='['){auto e=s.find(']',i);if(e==s.npos)return false;auto a=trim(s.substr(i,e-i));auto eq=a.find('=');auto key=trim(a.substr(0,eq));auto val=eq==a.npos?std::string{}:trim(a.substr(eq+1));if(val.size()>=2&&((val.front()=='"'&&val.back()=='"')||(val.front()=='\''&&val.back()=='\'')))val=val.substr(1,val.size()-2);bool found=false;for(const auto& x:n.attributes)if(x.name==key&&(eq==a.npos||x.value==val))found=true;if(!found)return false;i=e+1;}
  else if(c==':'){auto b=i;while(i<s.size()&&std::isalpha(static_cast<unsigned char>(s[i])))++i;auto pseudo=s.substr(b,i-b);if(pseudo=="first-child"){if(!n.parent)return false;bool first=true;for(const auto& ch:n.parent->children)if(ch->type==html::NodeType::Element){first=ch.get()==&n;break;}if(!first)return false;}else return false;}
  else return false;
 }
 return true;
}
bool match_chain(const html::Node& n,const std::vector<std::string>& parts,int idx){if(idx<0||!compound(n,parts[static_cast<std::size_t>(idx)]))return false;if(idx==0)return true;if(idx>=2&&parts[static_cast<std::size_t>(idx-1)]==">")return n.parent&&match_chain(*n.parent,parts,idx-2);const auto* p=n.parent;while(p){if(match_chain(*p,parts,idx-1))return true;p=p->parent;}return false;}
}
Specificity selector_specificity(std::string_view s){Specificity x;bool bracket=false;for(std::size_t i=0;i<s.size();++i){char c=s[i];if(c=='[')bracket=true;if(c==']')bracket=false;if(bracket&&c=='=')continue;if(c=='#')++x.ids;else if(c=='.'||c==':')++x.classes;else if(std::isalpha(static_cast<unsigned char>(c))&&(i==0||s[i-1]==' '||s[i-1]=='>'||s[i-1]==','))++x.types;}return x;}
bool matches_selector(const html::Node& n,std::string_view selector){std::string s=trim(std::string(selector));auto comma=s.find(',');if(comma!=s.npos){std::size_t p=0;while(p<s.size()){auto e=s.find(',',p);if(matches_selector(n,s.substr(p,e==s.npos?s.size()-p:e-p)))return true;if(e==s.npos)break;p=e+1;}return false;}auto parts=split_chain(s);return !parts.empty()&&match_chain(n,parts,static_cast<int>(parts.size())-1);}
}