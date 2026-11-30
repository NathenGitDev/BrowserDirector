#include "browserdirector/css/tokenizer.hpp"
#include <cctype>
#include <cstdlib>
namespace browserdirector::css {
Tokenizer::Tokenizer(std::string_view input):input_(input){}
std::vector<Token> Tokenizer::tokenize() const {
 std::vector<Token> out; std::size_t i=0;
 auto ident_start=[](unsigned char c){return std::isalpha(c)||c=='_'||c=='-'||c>=128;};
 while(i<input_.size()){
  unsigned char c=input_[i];
  if(std::isspace(c)){while(i<input_.size()&&std::isspace(static_cast<unsigned char>(input_[i])))++i;out.push_back({TokenType::Whitespace," "});continue;}
  if(c=='/'&&i+1<input_.size()&&input_[i+1]=='*'){i+=2;while(i+1<input_.size()&&!(input_[i]=='*'&&input_[i+1]=='/'))++i;i= i+1<input_.size()?i+2:input_.size();continue;}
  if(c=='"'||c=='\\'){char q=static_cast<char>(c);++i;std::string v;while(i<input_.size()&&input_[i]!=q){if(input_[i]=='\\'&&i+1<input_.size())++i;v+=input_[i++];}if(i<input_.size())++i;out.push_back({TokenType::String,v});continue;}
  if(c=='#'){++i;std::size_t s=i;while(i<input_.size()&&(std::isalnum(static_cast<unsigned char>(input_[i]))||input_[i]=='-'||input_[i]=='_'))++i;out.push_back({TokenType::Hash,input_.substr(s,i-s)});continue;}
  if(std::isdigit(c)||((c=='+'||c=='-'||c=='.')&&i+1<input_.size()&&(std::isdigit(static_cast<unsigned char>(input_[i+1]))||(c=='.'&&std::isdigit(static_cast<unsigned char>(input_[i+1])))))){
   std::size_t s=i;if(input_[i]=='+'||input_[i]=='-')++i;while(i<input_.size()&&std::isdigit(static_cast<unsigned char>(input_[i])))++i;if(i<input_.size()&&input_[i]=='.'){++i;while(i<input_.size()&&std::isdigit(static_cast<unsigned char>(input_[i])))++i;}
   std::string n=input_.substr(s,i-s);double d=std::strtod(n.c_str(),nullptr);
   if(i<input_.size()&&input_[i]=='%'){++i;out.push_back({TokenType::Percentage,input_.substr(s,i-s),d});}
   else if(i<input_.size()&&ident_start(static_cast<unsigned char>(input_[i]))){std::size_t u=i;while(i<input_.size()&&(ident_start(static_cast<unsigned char>(input_[i]))||std::isdigit(static_cast<unsigned char>(input_[i]))))++i;out.push_back({TokenType::Dimension,input_.substr(s,i-s),d});}
   else out.push_back({TokenType::Number,n,d});continue;
  }
  if(ident_start(c)){std::size_t s=i++;while(i<input_.size()&&(ident_start(static_cast<unsigned char>(input_[i]))||std::isdigit(static_cast<unsigned char>(input_[i]))))++i;out.push_back({TokenType::Ident,input_.substr(s,i-s)});continue;}
  TokenType t=TokenType::Delim;
  switch(c){case ':':t=TokenType::Colon;break;case ';':t=TokenType::Semicolon;break;case ',':t=TokenType::Comma;break;case '{':t=TokenType::OpenBrace;break;case '}':t=TokenType::CloseBrace;break;case '(':t=TokenType::OpenParen;break;case ')':t=TokenType::CloseParen;break;case '[':t=TokenType::OpenBracket;break;case ']':t=TokenType::CloseBracket;break;default:break;}
  out.push_back({t,std::string(1,static_cast<char>(c))});++i;
 }
 out.push_back({TokenType::End,{}});return out;
}
}