#include "browserdirector/css/parser.hpp"
#include "browserdirector/css/tokenizer.hpp"
#include <algorithm>
#include <cctype>
namespace browserdirector::css {
namespace { std::string lower(std::string s){std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});return s;} std::string trim(std::string s){auto a=s.find_first_not_of(" \\t\\r\\n");if(a==s.npos)return {};auto b=s.find_last_not_of(" \\t\\r\\n");return s.substr(a,b-a+1);} }
StyleSheet Parser::parse(std::string_view source) const {
 StyleSheet sheet;std::string input(source);std::size_t pos=0,order=0;
 while(pos<input.size()){
  auto open=input.find('{',pos);if(open==input.npos)break;auto close=input.find('}',open+1);if(close==input.npos)break;
  auto selector=trim(input.substr(pos,open-pos));auto body=input.substr(open+1,close-open-1);pos=close+1;
  if(selector.empty()||selector[0]=='@')continue;
  StyleRule rule;rule.selector=selector;rule.source_order=order++;
  std::size_t p=0;
  while(p<body.size()){
   auto semi=body.find(';',p);auto end=semi==body.npos?body.size():semi;auto colon=body.find(':',p);
   if(colon!=body.npos&&colon<end){auto name=lower(trim(body.substr(p,colon-p)));auto value=trim(body.substr(colon+1,end-colon-1));bool important=false;
    auto bang=value.rfind("!important");if(bang!=value.npos){important=true;value=trim(value.substr(0,bang));}
    if(!name.empty()&&!value.empty())rule.declarations.push_back({name,value,important});
   }
   p=end+1;
  }
  if(!rule.declarations.empty())sheet.rules.push_back(std::move(rule));
 }
 return sheet;
}
}