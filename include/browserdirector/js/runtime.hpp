#pragma once

#include "browserdirector/js/parser.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace browserdirector::js {

struct UndefinedValue {};
struct NullValue {};
struct ArrayValue;
struct ObjectValue;
struct FunctionValue;

class Value {
public:
    using Storage = std::variant<UndefinedValue, NullValue, bool, double, std::string,
        std::shared_ptr<ArrayValue>, std::shared_ptr<ObjectValue>, std::shared_ptr<FunctionValue>>;

    Value() : data_(UndefinedValue{}) {}
    explicit Value(NullValue value) : data_(value) {}
    explicit Value(bool value) : data_(value) {}
    explicit Value(double value) : data_(value) {}
    explicit Value(std::string value) : data_(std::move(value)) {}
    explicit Value(const char* value) : data_(std::string(value)) {}

    [[nodiscard]] bool is_undefined() const;
    [[nodiscard]] bool is_null() const;
    [[nodiscard]] bool truthy() const;
    [[nodiscard]] double to_number() const;
    [[nodiscard]] std::string to_string() const;
    [[nodiscard]] const Storage& storage() const { return data_; }

    static Value array();
    static Value object();
    static Value function(std::function<Value(const std::vector<Value>&)> callback);
    [[nodiscard]] bool is_function() const;
    [[nodiscard]] Value call(const std::vector<Value>& arguments) const;
    [[nodiscard]] Value get(const std::string& key) const;
    void set(const std::string& key, Value value);

private:
    explicit Value(std::shared_ptr<ArrayValue> value) : data_(std::move(value)) {}
    explicit Value(std::shared_ptr<ObjectValue> value) : data_(std::move(value)) {}
    explicit Value(std::shared_ptr<FunctionValue> value) : data_(std::move(value)) {}
    Storage data_;
};

struct ArrayValue { std::vector<Value> elements; };
struct ObjectValue { std::unordered_map<std::string, Value> properties; };
struct FunctionValue { std::function<Value(const std::vector<Value>&)> callback; };

struct RuntimeOptions {
    std::size_t maximum_loop_iterations{100'000};
    std::size_t maximum_environments{100'000};
    std::size_t maximum_call_depth{256};
};

struct RuntimeError {
    SourcePosition position;
    std::string message;
};

struct ExecutionResult {
    Value completion;
    std::vector<RuntimeError> errors;
    std::size_t executed_statements{0};
};

class Runtime final {
public:
    explicit Runtime(RuntimeOptions options = {});
    [[nodiscard]] ExecutionResult execute(const ParseResult& program);
    [[nodiscard]] Value global(const std::string& name) const;

private:
    struct Environment {
        std::unordered_map<std::string, Value> values;
        std::shared_ptr<Environment> parent;
    };

    struct Flow {
        Value value;
        bool returned{false};
    };

    [[nodiscard]] Value evaluate(const Expression& expression,
                                 const std::shared_ptr<Environment>& environment);
    [[nodiscard]] Flow execute_statement(const Statement& statement,
                                         const std::shared_ptr<Environment>& environment);
    [[nodiscard]] Value lookup(const std::shared_ptr<Environment>& environment,
                               const std::string& name) const;
    bool assign(const std::shared_ptr<Environment>& environment,
                const std::string& name, Value value);
    void report(SourcePosition position, std::string message);
    [[nodiscard]] std::shared_ptr<Environment> create_environment(
        std::shared_ptr<Environment> parent = {});

    RuntimeOptions options_;
    std::shared_ptr<Environment> global_;
    std::vector<std::shared_ptr<Environment>> environments_;
    ExecutionResult result_;
    std::size_t loop_iterations_{0};
    std::size_t call_depth_{0};
};

} // namespace browserdirector::js
