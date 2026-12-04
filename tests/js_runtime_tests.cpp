#include "browserdirector/js/lexer.hpp"
#include "browserdirector/js/parser.hpp"
#include "browserdirector/js/runtime.hpp"

#include <cassert>
#include <iostream>

int main() {
    using namespace browserdirector::js;
    const auto source = Lexer(
        "let total = 0; let i = 1; "
        "while (i <= 5) { total += i; i++; } "
        "if (total === 15) { total = total * 2; } "
        "let message = 'total=' + total; "
        "let values = [4, 8, 12]; let record = {answer: total};").tokenize();
    assert(source.errors.empty());
    const auto program = Parser(source.tokens).parse();
    assert(program.errors.empty());

    Runtime runtime;
    const auto result = runtime.execute(program);
    assert(result.errors.empty());
    assert(runtime.global("total").to_number() == 30.0);
    assert(runtime.global("i").to_number() == 6.0);
    assert(runtime.global("message").to_string() == "total=30");
    assert(runtime.global("values").get("1").to_number() == 8.0);
    assert(runtime.global("record").get("answer").to_number() == 30.0);

    const auto conditional = Lexer("let chosen = true ? 7 : 9;").tokenize();
    const auto conditional_program = Parser(conditional.tokens).parse();
    assert(conditional_program.errors.empty());
    Runtime conditional_runtime;
    conditional_runtime.execute(conditional_program);
    assert(conditional_runtime.global("chosen").to_number() == 7.0);

    const auto unsafe_loop = Lexer("while (true) {}").tokenize();
    const auto unsafe_program = Parser(unsafe_loop.tokens).parse();
    Runtime bounded({.maximum_loop_iterations = 8});
    const auto bounded_result = bounded.execute(unsafe_program);
    assert(!bounded_result.errors.empty());

    std::cout << "BrowserDirector JavaScript runtime tests passed\n";
}
