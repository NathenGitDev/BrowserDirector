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
        "let values = [4, 8, 12]; let record = {answer: total}; "
        "record.answer = total + 2; values[0] = 99;").tokenize();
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
    assert(runtime.global("record").get("answer").to_number() == 32.0);
    assert(runtime.global("values").get("0").to_number() == 99.0);

    const auto conditional = Lexer("let chosen = true ? 7 : 9;").tokenize();
    const auto conditional_program = Parser(conditional.tokens).parse();
    assert(conditional_program.errors.empty());
    Runtime conditional_runtime;
    conditional_runtime.execute(conditional_program);
    assert(conditional_runtime.global("chosen").to_number() == 7.0);

    const auto numeric_and_typeof = Lexer(
        "let radix = 0x2a + 0b10 + 0o10; "
        "let kind = typeof radix; let increment = 1; ++increment;").tokenize();
    const auto numeric_program = Parser(numeric_and_typeof.tokens).parse();
    assert(numeric_program.errors.empty());
    Runtime numeric_runtime;
    const auto numeric_result = numeric_runtime.execute(numeric_program);
    assert(numeric_result.errors.empty());
    assert(numeric_runtime.global("radix").to_number() == 60.0);
    assert(numeric_runtime.global("kind").to_string() == "number");
    assert(numeric_runtime.global("increment").to_number() == 2.0);

    const auto updates = Lexer(
        "let count = 2; let prior = count++; "
        "let greeting = 'hello'; greeting += '!';").tokenize();
    const auto updates_program = Parser(updates.tokens).parse();
    assert(updates_program.errors.empty());
    Runtime updates_runtime;
    const auto updates_result = updates_runtime.execute(updates_program);
    assert(updates_result.errors.empty());
    assert(updates_runtime.global("prior").to_number() == 2.0);
    assert(updates_runtime.global("count").to_number() == 3.0);
    assert(updates_runtime.global("greeting").to_string() == "hello!");

    const auto functions = Lexer(
        "function add(a, b) { return a + b; } "
        "function makeAdder(x) { function inner(y) { return x + y; } return inner; } "
        "function factorial(n) { if (n <= 1) return 1; return n * factorial(n - 1); } "
        "let sum = add(4, 5); let plusFive = makeAdder(5); "
        "let closed = plusFive(8); let factorialResult = factorial(5);").tokenize();
    assert(functions.errors.empty());
    const auto function_program = Parser(functions.tokens).parse();
    assert(function_program.errors.empty());
    Runtime function_runtime;
    const auto function_result = function_runtime.execute(function_program);
    assert(function_result.errors.empty());
    assert(function_runtime.global("sum").to_number() == 9.0);
    assert(function_runtime.global("closed").to_number() == 13.0);
    assert(function_runtime.global("factorialResult").to_number() == 120.0);

    const auto invalid_const = Lexer("const missing;").tokenize();
    const auto invalid_const_program = Parser(invalid_const.tokens).parse();
    assert(!invalid_const_program.errors.empty());

    const auto unsafe_loop = Lexer("while (true) {}").tokenize();
    const auto unsafe_program = Parser(unsafe_loop.tokens).parse();
    Runtime bounded({.maximum_loop_iterations = 8});
    const auto bounded_result = bounded.execute(unsafe_program);
    assert(!bounded_result.errors.empty());

    std::cout << "BrowserDirector JavaScript runtime tests passed\n";
}
