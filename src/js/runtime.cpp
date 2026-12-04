#include "browserdirector/js/runtime.hpp"

#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <limits>
#include <sstream>
#include <utility>

namespace browserdirector::js {
namespace {
double parse_number_literal(const std::string& source) {
    std::string text;
    text.reserve(source.size());
    for (const char ch : source) if (ch != '_') text.push_back(ch);
    if (text.size() > 2 && text[0] == '0') {
        int base = 0;
        if (text[1] == 'x' || text[1] == 'X') base = 16;
        else if (text[1] == 'b' || text[1] == 'B') base = 2;
        else if (text[1] == 'o' || text[1] == 'O') base = 8;
        if (base != 0) {
            char* end = nullptr;
            const auto value = std::strtoull(text.c_str() + 2, &end, base);
            return end != text.c_str() + 2 && *end == '\0'
                ? static_cast<double>(value) : std::numeric_limits<double>::quiet_NaN();
        }
    }
    char* end = nullptr;
    const double value = std::strtod(text.c_str(), &end);
    return end != text.c_str() && *end == '\0'
        ? value : std::numeric_limits<double>::quiet_NaN();
}

std::unique_ptr<Expression> clone_expression(const Expression* source) {
    if (!source) return {};
    auto copy = std::make_unique<Expression>();
    copy->kind = source->kind;
    copy->start = source->start;
    copy->value = source->value;
    for (const auto& child : source->children)
        copy->children.push_back(clone_expression(child.get()));
    return copy;
}

std::unique_ptr<Statement> clone_statement(const Statement* source) {
    if (!source) return {};
    auto copy = std::make_unique<Statement>();
    copy->kind = source->kind;
    copy->start = source->start;
    copy->declaration_kind = source->declaration_kind;
    copy->name = source->name;
    copy->parameters = source->parameters;
    copy->expression = clone_expression(source->expression.get());
    copy->body = clone_statement(source->body.get());
    copy->alternate = clone_statement(source->alternate.get());
    for (const auto& child : source->statements)
        copy->statements.push_back(clone_statement(child.get()));
    return copy;
}

bool strict_equal(const Value& left, const Value& right) {
    if (left.storage().index() != right.storage().index()) return false;
    if (const auto* value = std::get_if<bool>(&left.storage()))
        return *value == std::get<bool>(right.storage());
    if (const auto* value = std::get_if<double>(&left.storage()))
        return *value == std::get<double>(right.storage());
    if (const auto* value = std::get_if<std::string>(&left.storage()))
        return *value == std::get<std::string>(right.storage());
    return left.is_null() || left.is_undefined();
}
}

bool Value::is_undefined() const { return std::holds_alternative<UndefinedValue>(data_); }
bool Value::is_null() const { return std::holds_alternative<NullValue>(data_); }

bool Value::truthy() const {
    if (is_undefined() || is_null()) return false;
    if (const auto* value = std::get_if<bool>(&data_)) return *value;
    if (const auto* value = std::get_if<double>(&data_))
        return *value != 0.0 && !std::isnan(*value);
    if (const auto* value = std::get_if<std::string>(&data_)) return !value->empty();
    return true;
}

double Value::to_number() const {
    if (is_undefined()) return std::numeric_limits<double>::quiet_NaN();
    if (is_null()) return 0.0;
    if (const auto* value = std::get_if<bool>(&data_)) return *value ? 1.0 : 0.0;
    if (const auto* value = std::get_if<double>(&data_)) return *value;
    if (const auto* value = std::get_if<std::string>(&data_)) {
        if (value->empty()) return 0.0;
        char* end = nullptr;
        const double number = std::strtod(value->c_str(), &end);
        return end != value->c_str() && *end == '\0'
            ? number : std::numeric_limits<double>::quiet_NaN();
    }
    return std::numeric_limits<double>::quiet_NaN();
}

std::string Value::to_string() const {
    if (is_undefined()) return "undefined";
    if (is_null()) return "null";
    if (const auto* value = std::get_if<bool>(&data_)) return *value ? "true" : "false";
    if (const auto* value = std::get_if<double>(&data_)) {
        if (std::isnan(*value)) return "NaN";
        if (std::isinf(*value)) return *value < 0 ? "-Infinity" : "Infinity";
        std::ostringstream output;
        output << std::setprecision(15) << *value;
        return output.str();
    }
    if (const auto* value = std::get_if<std::string>(&data_)) return *value;
    if (const auto* value = std::get_if<std::shared_ptr<ArrayValue>>(&data_)) {
        std::string output;
        for (std::size_t i = 0; i < (*value)->elements.size(); ++i) {
            if (i) output += ',';
            if (!(*value)->elements[i].is_null() &&
                !(*value)->elements[i].is_undefined())
                output += (*value)->elements[i].to_string();
        }
        return output;
    }
    return "[object Object]";
}

Value Value::array() { return Value(std::make_shared<ArrayValue>()); }
Value Value::object() { return Value(std::make_shared<ObjectValue>()); }
Value Value::function(std::function<Value(const std::vector<Value>&)> callback) {
    auto function = std::make_shared<FunctionValue>();
    function->callback = std::move(callback);
    return Value(std::move(function));
}
bool Value::is_function() const {
    return std::holds_alternative<std::shared_ptr<FunctionValue>>(data_);
}
Value Value::call(const std::vector<Value>& arguments) const {
    const auto* function = std::get_if<std::shared_ptr<FunctionValue>>(&data_);
    return function && (*function)->callback ? (*function)->callback(arguments) : Value{};
}

Value Value::get(const std::string& key) const {
    if (const auto* object = std::get_if<std::shared_ptr<ObjectValue>>(&data_)) {
        const auto found = (*object)->properties.find(key);
        return found == (*object)->properties.end() ? Value{} : found->second;
    }
    if (const auto* array = std::get_if<std::shared_ptr<ArrayValue>>(&data_)) {
        if (key == "length") return Value(static_cast<double>((*array)->elements.size()));
        char* end = nullptr;
        const auto index = std::strtoul(key.c_str(), &end, 10);
        if (end != key.c_str() && *end == '\0' && index < (*array)->elements.size())
            return (*array)->elements[index];
    }
    return {};
}

void Value::set(const std::string& key, Value value) {
    if (auto* object = std::get_if<std::shared_ptr<ObjectValue>>(&data_)) {
        (*object)->properties[key] = std::move(value);
        return;
    }
    if (auto* array = std::get_if<std::shared_ptr<ArrayValue>>(&data_)) {
        if (key == "length") {
            const double requested = value.to_number();
            if (std::isfinite(requested) && requested >= 0.0 && requested <= 1'000'000.0)
                (*array)->elements.resize(static_cast<std::size_t>(requested));
            return;
        }
        char* end = nullptr;
        const auto index = std::strtoul(key.c_str(), &end, 10);
        if (end != key.c_str() && *end == '\0' && index < 1'000'000U) {
            if (index >= (*array)->elements.size())
                (*array)->elements.resize(index + 1);
            (*array)->elements[index] = std::move(value);
        }
    }
}

Runtime::Runtime(RuntimeOptions options) : options_(options) {
    global_ = std::make_shared<Environment>();
    environments_.push_back(global_);
}

std::shared_ptr<Runtime::Environment> Runtime::create_environment(
    std::shared_ptr<Environment> parent) {
    if (environments_.size() >= options_.maximum_environments) {
        report({}, "Maximum runtime environment count exceeded");
        return {};
    }
    auto environment = std::make_shared<Environment>();
    environment->parent = std::move(parent);
    environments_.push_back(environment);
    return environment;
}

void Runtime::report(SourcePosition position, std::string message) {
    result_.errors.push_back({position, std::move(message)});
}

Value Runtime::lookup(const std::shared_ptr<Environment>& environment,
                      const std::string& name) const {
    for (auto current = environment; current; current = current->parent) {
        const auto found = current->values.find(name);
        if (found != current->values.end()) return found->second;
    }
    return {};
}

bool Runtime::assign(const std::shared_ptr<Environment>& environment,
                     const std::string& name, Value value) {
    for (auto current = environment; current; current = current->parent) {
        const auto found = current->values.find(name);
        if (found != current->values.end()) {
            found->second = std::move(value);
            return true;
        }
    }
    return false;
}

Value Runtime::evaluate(const Expression& expression,
                        const std::shared_ptr<Environment>& environment) {
    const auto child = [&](std::size_t index) -> Value {
        return index < expression.children.size()
            ? evaluate(*expression.children[index], environment) : Value{};
    };
    switch (expression.kind) {
    case ExpressionKind::Identifier:
        return lookup(environment, expression.value);
    case ExpressionKind::Number:
        return Value(parse_number_literal(expression.value));
    case ExpressionKind::String: return Value(expression.value);
    case ExpressionKind::Boolean: return Value(expression.value == "true");
    case ExpressionKind::Null: return Value(NullValue{});
    case ExpressionKind::Array: {
        auto array = Value::array();
        for (const auto& item : expression.children)
            array.set(std::to_string(static_cast<std::size_t>(
                          array.get("length").to_number())),
                      evaluate(*item, environment));
        return array;
    }
    case ExpressionKind::Object: {
        auto object = Value::object();
        for (const auto& property : expression.children) {
            if (!property) continue;
            const auto value = property->children.empty()
                ? lookup(environment, property->value)
                : evaluate(*property->children.front(), environment);
            object.set(property->value, value);
        }
        return object;
    }
    case ExpressionKind::Member:
        return child(0).get(expression.value);
    case ExpressionKind::Index: {
        const auto object = child(0);
        const auto index = child(1);
        return object.get(index.to_string());
    }
    case ExpressionKind::Unary: {
        const auto value = child(0);
        if (expression.value == "!") return Value(!value.truthy());
        if (expression.value == "+") return Value(value.to_number());
        if (expression.value == "-") return Value(-value.to_number());
        if (expression.value == "~") return Value(static_cast<double>(~static_cast<long long>(value.to_number())));
        if (expression.value == "typeof") {
            const auto& storage = value.storage();
            if (std::holds_alternative<UndefinedValue>(storage)) return Value("undefined");
            if (std::holds_alternative<NullValue>(storage)) return Value("object");
            if (std::holds_alternative<bool>(storage)) return Value("boolean");
            if (std::holds_alternative<double>(storage)) return Value("number");
            if (std::holds_alternative<std::string>(storage)) return Value("string");
            return Value("object");
        }
        if (expression.value == "void") return Value{};
        if (expression.value == "++" || expression.value == "--") {
            if (!expression.children.empty() &&
                expression.children[0]->kind == ExpressionKind::Identifier) {
                const auto& name = expression.children[0]->value;
                const Value next(value.to_number() + (expression.value == "++" ? 1.0 : -1.0));
                if (!assign(environment, name, next))
                    report(expression.start, "Unknown variable: " + name);
                return next;
            }
        }
        report(expression.start, "Unary operator is not supported by this runtime stage");
        return {};
    }
    case ExpressionKind::Update: {
        if (expression.children.empty() ||
            expression.children[0]->kind != ExpressionKind::Identifier) {
            report(expression.start, "Update target must be an identifier");
            return {};
        }
        const auto& name = expression.children[0]->value;
        const auto previous = lookup(environment, name);
        const auto next = Value(previous.to_number() +
            (expression.value == "++" ? 1.0 : -1.0));
        if (!assign(environment, name, next)) report(expression.start, "Unknown variable: " + name);
        return previous;
    }
    case ExpressionKind::Assignment: {
        if (expression.children.size() != 2) {
            report(expression.start, "Assignment expression is malformed");
            return {};
        }
        const auto& target = *expression.children[0];
        Value previous;
        if (target.kind == ExpressionKind::Identifier)
            previous = lookup(environment, target.value);
        else if (target.kind == ExpressionKind::Member && !target.children.empty())
            previous = evaluate(*target.children[0], environment).get(target.value);
        else if (target.kind == ExpressionKind::Index && target.children.size() == 2)
            previous = evaluate(*target.children[0], environment).get(
                evaluate(*target.children[1], environment).to_string());
        else {
            report(expression.start, "Assignment target is not supported");
            return {};
        }

        const auto right = child(1);
        Value value = right;
        if (expression.value != "=") {
            const auto op = expression.value.substr(0, expression.value.size() - 1);
            if (op == "+") {
                if (std::holds_alternative<std::string>(previous.storage()) ||
                    std::holds_alternative<std::string>(right.storage()))
                    value = Value(previous.to_string() + right.to_string());
                else value = Value(previous.to_number() + right.to_number());
            }
            else if (op == "-") value = Value(previous.to_number() - right.to_number());
            else if (op == "*") value = Value(previous.to_number() * right.to_number());
            else if (op == "/") value = Value(previous.to_number() / right.to_number());
            else if (op == "%") value = Value(std::fmod(previous.to_number(), right.to_number()));
            else { report(expression.start, "Assignment operator is not supported"); return {}; }
        }

        if (target.kind == ExpressionKind::Identifier) {
            if (!assign(environment, target.value, value))
                environment->values[target.value] = value;
        } else if (target.kind == ExpressionKind::Member) {
            auto object = evaluate(*target.children[0], environment);
            object.set(target.value, value);
        } else {
            auto object = evaluate(*target.children[0], environment);
            const auto key = evaluate(*target.children[1], environment).to_string();
            object.set(key, value);
        }
        return value;
    }
    case ExpressionKind::Binary: {
        const auto left = child(0);
        if (expression.value == "&&") return left.truthy() ? child(1) : left;
        if (expression.value == "||") return left.truthy() ? left : child(1);
        if (expression.value == "??") return (left.is_null() || left.is_undefined()) ? child(1) : left;
        const auto right = child(1);
        const auto& op = expression.value;
        if (op == "+") {
            if (std::holds_alternative<std::string>(left.storage()) ||
                std::holds_alternative<std::string>(right.storage()))
                return Value(left.to_string() + right.to_string());
            return Value(left.to_number() + right.to_number());
        }
        if (op == "-") return Value(left.to_number() - right.to_number());
        if (op == "*") return Value(left.to_number() * right.to_number());
        if (op == "/") return Value(left.to_number() / right.to_number());
        if (op == "%") return Value(std::fmod(left.to_number(), right.to_number()));
        if (op == "**") return Value(std::pow(left.to_number(), right.to_number()));
        if (op == "===") return Value(strict_equal(left, right));
        if (op == "!==" ) return Value(!strict_equal(left, right));
        if (op == "==" || op == "!=") {
            const bool equal = strict_equal(left, right) || left.to_number() == right.to_number();
            return Value(op == "==" ? equal : !equal);
        }
        if (op == "<" || op == ">" || op == "<=" || op == ">=") {
            if (std::holds_alternative<std::string>(left.storage()) &&
                std::holds_alternative<std::string>(right.storage())) {
                const auto a = left.to_string(), b = right.to_string();
                if (op == "<") return Value(a < b);
                if (op == ">") return Value(a > b);
                if (op == "<=") return Value(a <= b);
                return Value(a >= b);
            }
            const auto a = left.to_number(), b = right.to_number();
            if (op == "<") return Value(a < b);
            if (op == ">") return Value(a > b);
            if (op == "<=") return Value(a <= b);
            return Value(a >= b);
        }
        report(expression.start, "Binary operator is not supported: " + op);
        return {};
    }
    case ExpressionKind::Conditional:
        return child(0).truthy() ? child(1) : child(2);
    case ExpressionKind::Call: {
        if (expression.children.empty()) return {};
        const auto callee = evaluate(*expression.children.front(), environment);
        if (!callee.is_function()) {
            report(expression.start, "Value is not callable");
            return {};
        }
        std::vector<Value> arguments;
        arguments.reserve(expression.children.size() - 1);
        for (std::size_t i = 1; i < expression.children.size(); ++i)
            arguments.push_back(evaluate(*expression.children[i], environment));
        return callee.call(arguments);
    }
    }
    return {};
}

Runtime::Flow Runtime::execute_statement(
    const Statement& statement, const std::shared_ptr<Environment>& environment) {
    ++result_.executed_statements;
    switch (statement.kind) {
    case StatementKind::Empty: return {};
    case StatementKind::Expression:
        return {statement.expression ? evaluate(*statement.expression, environment) : Value{}, false};
    case StatementKind::Variable: {
        Value value;
        if (statement.expression) value = evaluate(*statement.expression, environment);
        environment->values[statement.name] = value;
        return {value, false};
    }
    case StatementKind::Block: {
        auto block = create_environment(environment);
        if (!block) return {};
        Value last;
        for (const auto& child : statement.statements) {
            if (!child) continue;
            auto flow = execute_statement(*child, block);
            last = flow.value;
            if (flow.returned) return flow;
        }
        return {last, false};
    }
    case StatementKind::If: {
        const bool condition = statement.expression &&
            evaluate(*statement.expression, environment).truthy();
        const auto* branch = condition ? statement.body.get() : statement.alternate.get();
        return branch ? execute_statement(*branch, environment) : Flow{};
    }
    case StatementKind::While: {
        Value last;
        while (statement.expression && evaluate(*statement.expression, environment).truthy()) {
            if (++loop_iterations_ > options_.maximum_loop_iterations) {
                report(statement.start, "Maximum loop iteration limit exceeded");
                break;
            }
            if (statement.body) {
                auto flow = execute_statement(*statement.body, environment);
                last = flow.value;
                if (flow.returned) return flow;
            }
        }
        return {last, false};
    }
    case StatementKind::Function: {
        auto body_copy = clone_statement(statement.body.get());
        auto body = std::shared_ptr<Statement>(body_copy.release());
        const std::weak_ptr<Environment> closure = environment;
        const auto parameters = statement.parameters;
        const auto function_start = statement.start;
        auto function = Value::function(
            [this, body, closure, parameters, function_start](const std::vector<Value>& arguments) {
                if (call_depth_ >= options_.maximum_call_depth) {
                    report(function_start, "Maximum function call depth exceeded");
                    return Value{};
                }
                const auto captured_environment = closure.lock();
                if (!captured_environment) {
                    report(function_start, "Function's lexical environment is unavailable");
                    return Value{};
                }
                ++call_depth_;
                auto call_environment = create_environment(captured_environment);
                if (!call_environment) { --call_depth_; return Value{}; }
                for (std::size_t i = 0; i < parameters.size(); ++i)
                    call_environment->values[parameters[i]] =
                        i < arguments.size() ? arguments[i] : Value{};
                const auto flow = body
                    ? execute_statement(*body, call_environment) : Flow{};
                --call_depth_;
                return flow.returned ? flow.value : Value{};
            });
        environment->values[statement.name] = function;
        return {function, false};
    }
    case StatementKind::Return:
        return {statement.expression ? evaluate(*statement.expression, environment) : Value{}, true};
    }
    return {};
}

ExecutionResult Runtime::execute(const ParseResult& program) {
    result_ = {};
    loop_iterations_ = 0;
    call_depth_ = 0;
    for (const auto& statement : program.statements) {
        if (!statement) continue;
        auto flow = execute_statement(*statement, global_);
        result_.completion = flow.value;
        if (flow.returned) break;
    }
    return std::move(result_);
}

Value Runtime::global(const std::string& name) const {
    return lookup(global_, name);
}

} // namespace browserdirector::js
