#include "browserdirector/js/lexer.hpp"
#include "browserdirector/js/parser.hpp"

#include <cassert>
#include <iostream>

int main() {
    using namespace browserdirector::js;
    const auto tokens = Lexer(
        "const answer = 40 + 2; let total = answer * 3; "
        "if (total >= 100) { total = total - 1; } else total++; "
        "while (total < 130) total += 1;").tokenize();
    assert(tokens.errors.empty());

    const auto parsed = Parser(tokens.tokens).parse();
    assert(parsed.errors.empty());
    assert(parsed.statements.size() == 5);
    assert(parsed.statements[0]->kind == StatementKind::Variable);
    assert(parsed.statements[0]->declaration_kind == "const");
    assert(parsed.statements[0]->expression->kind == ExpressionKind::Binary);
    assert(parsed.statements[1]->kind == StatementKind::Variable);
    assert(parsed.statements[2]->kind == StatementKind::If);
    assert(parsed.statements[2]->body->kind == StatementKind::Block);
    assert(parsed.statements[2]->alternate->kind == StatementKind::Expression);
    assert(parsed.statements[3]->kind == StatementKind::While);

    const auto nested = Lexer("let x = call(1, 2 + 3).value;").tokenize();
    const auto nested_parsed = Parser(nested.tokens).parse();
    assert(nested_parsed.errors.empty());
    assert(nested_parsed.statements.size() == 1);
    assert(nested_parsed.statements[0]->expression->kind == ExpressionKind::Assignment);

    const auto malformed = Lexer("const = ;").tokenize();
    const auto malformed_parsed = Parser(malformed.tokens).parse();
    assert(!malformed_parsed.errors.empty());

    const auto limited = Parser(tokens.tokens, {.maximum_nesting = 2}).parse();
    assert(!limited.errors.empty());

    std::cout << "BrowserDirector JavaScript parser tests passed\n";
}
