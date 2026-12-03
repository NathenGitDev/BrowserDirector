#include "browserdirector/js/lexer.hpp"

#include <cassert>
#include <iostream>
#include <string>

int main() {
    using namespace browserdirector::js;
    const auto result = Lexer(
        "const total = 12.5e+2; // comment\n"
        "let text = 'hello\\nworld'; /* block */ "
        "if (total >= 100 && true) total += 1;").tokenize();
    assert(result.errors.empty());
    assert(!result.tokens.empty());
    assert(result.tokens.front().kind == TokenKind::Keyword);
    assert(result.tokens.front().lexeme == "const");

    bool saw_number = false, saw_decoded_string = false, saw_operator = false;
    for (const auto& token : result.tokens) {
        if (token.kind == TokenKind::Number && token.lexeme == "12.5e+2")
            saw_number = true;
        if (token.kind == TokenKind::String && token.decoded == "hello\nworld")
            saw_decoded_string = true;
        if (token.kind == TokenKind::Punctuator && token.lexeme == "+=")
            saw_operator = true;
    }
    assert(saw_number && saw_decoded_string && saw_operator);

    const auto positions = Lexer("a\nb").tokenize();
    assert(positions.tokens[0].start.line == 1);
    assert(positions.tokens[1].start.line == 2);
    assert(positions.tokens[1].start.column == 1);

    const auto malformed = Lexer("'unterminated").tokenize();
    assert(!malformed.errors.empty());
    assert(malformed.tokens.front().kind == TokenKind::Invalid);

    const auto comments = Lexer("/* never closed").tokenize();
    assert(!comments.errors.empty());

    const auto limited = Lexer("a b c", {.maximum_tokens = 2}).tokenize();
    assert(!limited.errors.empty());

    std::cout << "BrowserDirector JavaScript lexer tests passed\n";
}
