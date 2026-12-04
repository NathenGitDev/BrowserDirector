#include "browserdirector/js/parser.hpp"

#include <algorithm>
#include <utility>

namespace browserdirector::js {

Parser::Parser(const std::vector<Token>& tokens, ParserOptions options)
    : tokens_(tokens), options_(options) {}

const Token& Parser::peek(std::size_t lookahead) const {
    if (tokens_.empty()) {
        static const Token end{};
        return end;
    }
    const auto index = std::min(index_ + lookahead, tokens_.size() - 1);
    return tokens_[index];
}
bool Parser::at_end() const { return peek().kind == TokenKind::End; }
const Token& Parser::consume() {
    const auto& token = peek();
    if (!at_end()) ++index_;
    return token;
}
bool Parser::match(std::string_view lexeme) {
    if (peek().lexeme != lexeme) return false;
    consume();
    return true;
}
bool Parser::match_keyword(std::string_view keyword) {
    if (peek().kind != TokenKind::Keyword || peek().lexeme != keyword) return false;
    consume();
    return true;
}
bool Parser::expect(std::string_view lexeme, std::string message) {
    if (match(lexeme)) return true;
    error(std::move(message));
    return false;
}
void Parser::error(std::string message) {
    result_.errors.push_back({peek().start, std::move(message)});
}
bool Parser::enter_nesting() {
    if (nesting_ >= options_.maximum_nesting) {
        error("Maximum parser nesting depth exceeded");
        return false;
    }
    ++nesting_;
    return true;
}
void Parser::leave_nesting() { if (nesting_ > 0) --nesting_; }

std::unique_ptr<Expression> Parser::make_expression(ExpressionKind kind, const Token& token) {
    if (++nodes_ > options_.maximum_nodes) {
        error("Maximum syntax node count exceeded");
        return {};
    }
    auto expression = std::make_unique<Expression>();
    expression->kind = kind;
    expression->start = token.start;
    expression->value = token.lexeme;
    return expression;
}

void Parser::synchronize() {
    while (!at_end()) {
        if (index_ > 0 && tokens_[index_ - 1].lexeme == ";") return;
        if (peek().lexeme == "}") return;
        if (peek().kind == TokenKind::Keyword) {
            const auto& word = peek().lexeme;
            if (word == "const" || word == "let" || word == "var" ||
                word == "if" || word == "while" || word == "return") return;
        }
        consume();
    }
}

std::unique_ptr<Statement> Parser::parse_block() {
    const auto start = consume();
    auto statement = std::make_unique<Statement>();
    statement->kind = StatementKind::Block;
    statement->start = start.start;
    if (!enter_nesting()) return statement;
    while (!at_end() && peek().lexeme != "}") {
        const auto before = index_;
        auto child = parse_statement();
        if (child) statement->statements.push_back(std::move(child));
        if (index_ == before) consume();
    }
    expect("}", "Expected '}' after block");
    leave_nesting();
    return statement;
}

std::unique_ptr<Statement> Parser::parse_variable_statement(bool consume_semicolon) {
    const auto keyword = consume();
    auto statement = std::make_unique<Statement>();
    statement->kind = StatementKind::Variable;
    statement->start = keyword.start;
    statement->declaration_kind = keyword.lexeme;
    if (peek().kind != TokenKind::Identifier) {
        error("Expected identifier after variable declaration");
        return statement;
    }
    statement->name = consume().lexeme;
    const bool has_initializer = match("=");
    if (has_initializer) statement->expression = parse_expression(2);
    else if (statement->declaration_kind == "const")
        error("A const declaration requires an initializer");
    if (consume_semicolon) match(";");
    return statement;
}

std::unique_ptr<Statement> Parser::parse_statement() {
    if (match(";")) {
        auto statement = std::make_unique<Statement>();
        statement->kind = StatementKind::Empty;
        statement->start = tokens_[index_ - 1].start;
        return statement;
    }
    if (peek().lexeme == "{") return parse_block();
    if (peek().kind == TokenKind::Keyword &&
        (peek().lexeme == "let" || peek().lexeme == "const" || peek().lexeme == "var"))
        return parse_variable_statement();

    if (match_keyword("function")) {
        const auto start = tokens_[index_ - 1];
        auto statement = std::make_unique<Statement>();
        statement->kind = StatementKind::Function;
        statement->start = start.start;
        if (peek().kind != TokenKind::Identifier) {
            error("Expected function name");
            return statement;
        }
        statement->name = consume().lexeme;
        expect("(", "Expected '(' after function name");
        while (!at_end() && peek().lexeme != ")") {
            if (peek().kind != TokenKind::Identifier) {
                error("Expected parameter name");
                break;
            }
            statement->parameters.push_back(consume().lexeme);
            if (!match(",")) break;
        }
        expect(")", "Expected ')' after function parameters");
        if (peek().lexeme == "{") statement->body = parse_block();
        else error("Expected function body");
        return statement;
    }

    if (match_keyword("if")) {
        const auto start = tokens_[index_ - 1];
        auto statement = std::make_unique<Statement>();
        statement->kind = StatementKind::If;
        statement->start = start.start;
        expect("(", "Expected '(' after if");
        statement->expression = parse_expression();
        expect(")", "Expected ')' after if condition");
        statement->body = parse_statement();
        if (match_keyword("else")) statement->alternate = parse_statement();
        return statement;
    }
    if (match_keyword("while")) {
        const auto start = tokens_[index_ - 1];
        auto statement = std::make_unique<Statement>();
        statement->kind = StatementKind::While;
        statement->start = start.start;
        expect("(", "Expected '(' after while");
        statement->expression = parse_expression();
        expect(")", "Expected ')' after while condition");
        statement->body = parse_statement();
        return statement;
    }
    if (match_keyword("return")) {
        const auto start = tokens_[index_ - 1];
        auto statement = std::make_unique<Statement>();
        statement->kind = StatementKind::Return;
        statement->start = start.start;
        if (!at_end() && peek().lexeme != ";" && peek().lexeme != "}")
            statement->expression = parse_expression();
        match(";");
        return statement;
    }

    auto statement = std::make_unique<Statement>();
    statement->kind = StatementKind::Expression;
    statement->start = peek().start;
    statement->expression = parse_expression();
    if (!statement->expression) synchronize();
    else match(";");
    return statement;
}

int Parser::precedence(const Token& token) const {
    const auto& op = token.lexeme;
    if (op == "=" || op == "+=" || op == "-=" || op == "*=" || op == "/=" ||
        op == "%=" || op == "&&=" || op == "||=" || op == "??=") return 2;
    if (op == "?") return 3;
    if (op == "??") return 4;
    if (op == "||") return 5;
    if (op == "&&") return 6;
    if (op == "==" || op == "!=" || op == "===" || op == "!==") return 7;
    if (op == "<" || op == ">" || op == "<=" || op == ">=" ||
        (token.kind == TokenKind::Keyword && (op == "in" || op == "instanceof"))) return 8;
    if (op == "+" || op == "-") return 9;
    if (op == "*" || op == "/" || op == "%") return 10;
    if (op == "**") return 11;
    return 0;
}
bool Parser::right_associative(const Token& token) const {
    return precedence(token) == 2 || token.lexeme == "**";
}

std::unique_ptr<Expression> Parser::parse_expression(int minimum_precedence) {
    if (!enter_nesting()) return {};
    auto left = parse_prefix();
    if (!left) { leave_nesting(); return {}; }
    left = parse_postfix(std::move(left));

    while (!at_end()) {
        const Token op = peek();
        const int level = precedence(op);
        if (level < minimum_precedence || level == 0) break;
        consume();

        if (op.lexeme == "?") {
            auto conditional = make_expression(ExpressionKind::Conditional, op);
            if (!conditional) break;
            conditional->children.push_back(std::move(left));
            conditional->children.push_back(parse_expression());
            expect(":", "Expected ':' in conditional expression");
            conditional->children.push_back(parse_expression(2));
            left = std::move(conditional);
            continue;
        }

        auto right = parse_expression(level + (right_associative(op) ? 0 : 1));
        if (!right) {
            error("Expected expression after operator");
            break;
        }
        const auto kind = level == 2 ? ExpressionKind::Assignment : ExpressionKind::Binary;
        auto combined = make_expression(kind, op);
        if (!combined) break;
        combined->children.push_back(std::move(left));
        combined->children.push_back(std::move(right));
        left = std::move(combined);
    }
    leave_nesting();
    return left;
}

std::unique_ptr<Expression> Parser::parse_prefix() {
    const Token token = consume();
    if (token.kind == TokenKind::Identifier)
        return make_expression(ExpressionKind::Identifier, token);
    if (token.kind == TokenKind::Number)
        return make_expression(ExpressionKind::Number, token);
    if (token.kind == TokenKind::String) {
        auto expression = make_expression(ExpressionKind::String, token);
        if (expression) expression->value = token.decoded;
        return expression;
    }
    if (token.kind == TokenKind::Keyword) {
        if (token.lexeme == "true" || token.lexeme == "false")
            return make_expression(ExpressionKind::Boolean, token);
        if (token.lexeme == "null") return make_expression(ExpressionKind::Null, token);
        if (token.lexeme == "typeof" || token.lexeme == "void" ||
            token.lexeme == "delete" || token.lexeme == "new") {
            auto expression = make_expression(ExpressionKind::Unary, token);
            if (expression) expression->children.push_back(parse_expression(11));
            return expression;
        }
    }
    if (token.lexeme == "!" || token.lexeme == "~" || token.lexeme == "+" ||
        token.lexeme == "-" || token.lexeme == "++" || token.lexeme == "--") {
        auto expression = make_expression(ExpressionKind::Unary, token);
        if (expression) expression->children.push_back(parse_expression(11));
        return expression;
    }
    if (token.lexeme == "(") {
        auto expression = parse_expression();
        expect(")", "Expected ')' after expression");
        return expression;
    }
    if (token.lexeme == "[") {
        auto array = make_expression(ExpressionKind::Array, token);
        if (!array) return {};
        while (!at_end() && peek().lexeme != "]") {
            array->children.push_back(parse_expression(2));
            if (!match(",")) break;
        }
        expect("]", "Expected ']' after array literal");
        return array;
    }
    if (token.lexeme == "{") {
        auto object = make_expression(ExpressionKind::Object, token);
        if (!object) return {};
        while (!at_end() && peek().lexeme != "}") {
            if (peek().kind != TokenKind::Identifier && peek().kind != TokenKind::String &&
                peek().kind != TokenKind::Number) {
                error("Expected property name in object literal");
                break;
            }
            const Token key = consume();
            auto property = make_expression(ExpressionKind::Identifier, key);
            if (property) {
                if (match(":")) property->children.push_back(parse_expression(2));
                object->children.push_back(std::move(property));
            }
            if (!match(",")) break;
        }
        expect("}", "Expected '}' after object literal");
        return object;
    }
    error("Expected expression");
    return {};
}

std::unique_ptr<Expression> Parser::parse_postfix(std::unique_ptr<Expression> expression) {
    while (!at_end()) {
        if (match("(")) {
            const Token call_token = tokens_[index_ - 1];
            auto call = make_expression(ExpressionKind::Call, call_token);
            if (!call) return expression;
            call->children.push_back(std::move(expression));
            while (!at_end() && peek().lexeme != ")") {
                call->children.push_back(parse_expression(2));
                if (!match(",")) break;
            }
            expect(")", "Expected ')' after arguments");
            expression = std::move(call);
        } else if (match(".")) {
            const Token member_token = tokens_[index_ - 1];
            if (peek().kind != TokenKind::Identifier) {
                error("Expected property name after '.'");
                return expression;
            }
            auto member = make_expression(ExpressionKind::Member, member_token);
            if (!member) return expression;
            member->children.push_back(std::move(expression));
            member->value = consume().lexeme;
            expression = std::move(member);
        } else if (match("[")) {
            const Token index_token = tokens_[index_ - 1];
            auto indexed = make_expression(ExpressionKind::Index, index_token);
            if (!indexed) return expression;
            indexed->children.push_back(std::move(expression));
            indexed->children.push_back(parse_expression());
            expect("]", "Expected ']' after computed property");
            expression = std::move(indexed);
        } else if (peek().lexeme == "++" || peek().lexeme == "--") {
            const Token op = consume();
            auto update = make_expression(ExpressionKind::Update, op);
            if (!update) return expression;
            update->children.push_back(std::move(expression));
            expression = std::move(update);
        } else break;
    }
    return expression;
}

ParseResult Parser::parse() {
    result_ = {};
    index_ = nesting_ = nodes_ = 0;
    while (!at_end()) {
        const auto before = index_;
        auto statement = parse_statement();
        if (statement) result_.statements.push_back(std::move(statement));
        if (index_ == before) consume();
    }
    return std::move(result_);
}

} // namespace browserdirector::js
