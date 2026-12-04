#pragma once

#include "browserdirector/js/lexer.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace browserdirector::js {

enum class ExpressionKind {
    Identifier, Number, String, Boolean, Null, Unary, Binary, Assignment,
    Conditional, Call, Member, Index, Array, Object, Update
};

struct Expression {
    ExpressionKind kind{ExpressionKind::Identifier};
    SourcePosition start;
    std::string value;
    std::vector<std::unique_ptr<Expression>> children;
};

enum class StatementKind {
    Empty, Expression, Variable, Block, If, While, Function, Return
};

struct Statement {
    StatementKind kind{StatementKind::Empty};
    SourcePosition start;
    std::string declaration_kind;
    std::string name;
    std::vector<std::string> parameters;
    std::unique_ptr<Expression> expression;
    std::unique_ptr<Statement> body;
    std::unique_ptr<Statement> alternate;
    std::vector<std::unique_ptr<Statement>> statements;
};

struct ParseError {
    SourcePosition position;
    std::string message;
};

struct ParserOptions {
    std::size_t maximum_nesting{512};
    std::size_t maximum_nodes{1'000'000};
};

struct ParseResult {
    std::vector<std::unique_ptr<Statement>> statements;
    std::vector<ParseError> errors;
};

class Parser final {
public:
    explicit Parser(const std::vector<Token>& tokens, ParserOptions options = {});
    [[nodiscard]] ParseResult parse();

private:
    [[nodiscard]] const Token& peek(std::size_t lookahead = 0) const;
    bool match(std::string_view lexeme);
    bool match_keyword(std::string_view keyword);
    const Token& consume();
    bool expect(std::string_view lexeme, std::string message);
    void error(std::string message);
    [[nodiscard]] bool at_end() const;
    [[nodiscard]] std::unique_ptr<Statement> parse_statement();
    [[nodiscard]] std::unique_ptr<Statement> parse_block();
    [[nodiscard]] std::unique_ptr<Statement> parse_variable_statement(bool consume_semicolon = true);
    [[nodiscard]] std::unique_ptr<Expression> parse_expression(int minimum_precedence = 1);
    [[nodiscard]] std::unique_ptr<Expression> parse_prefix();
    [[nodiscard]] std::unique_ptr<Expression> parse_postfix(std::unique_ptr<Expression> expression);
    [[nodiscard]] std::unique_ptr<Expression> make_expression(ExpressionKind kind, const Token& token);
    [[nodiscard]] int precedence(const Token& token) const;
    [[nodiscard]] bool right_associative(const Token& token) const;
    void synchronize();
    bool enter_nesting();
    void leave_nesting();

    const std::vector<Token>& tokens_;
    ParserOptions options_;
    std::size_t index_{0};
    std::size_t nesting_{0};
    std::size_t nodes_{0};
    ParseResult result_;
};

} // namespace browserdirector::js
