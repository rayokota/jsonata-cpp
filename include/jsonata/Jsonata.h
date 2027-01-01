/**
 * jsonata-cpp is the JSONata C++ reference port
 *
 * Copyright Dashjoin GmbH. https://dashjoin.com
 * Copyright Robert Yokota
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *    http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

// Derived from Javascript code under this license:
/**
 * © Copyright IBM Corp. 2016, 2017 All Rights Reserved
 *   Project name: JSONata
 *   This project is licensed under the MIT License, see LICENSE
 */
#pragma once

#include <any>
#include <type_traits>
#include <limits>
#include <cstdint>
#include <cmath>
#include <chrono>
#include <functional>
#include <memory>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

#include "jsonata/IRegex.h"
#include "jsonata/Parser.h"

// Forward declarations
namespace jsonata {
class JException;
namespace utils {
class Signature;
}
namespace json {
struct JsonValue;
}
}  // namespace jsonata

namespace jsonata {

// Forward declaration for callback types
class Frame;
using EntryCallback = std::function<void(
    std::shared_ptr<Parser::Symbol>, const std::any&, std::shared_ptr<Frame>)>;
using ExitCallback =
    std::function<void(std::shared_ptr<Parser::Symbol>, const std::any&,
                       std::shared_ptr<Frame>, const std::any&)>;

/**
 * Frame class for variable bindings and scope management
 */
class Frame {
  private:
    friend class Jsonata;

    // Like lookup(), but keeps the ids that a transform gives to objects (see
    // Utils::ObjectId)
    std::any lookupWithIds(const std::string& name) const;

    std::shared_ptr<Frame> parent_;
    nlohmann::ordered_map<std::string, std::any> bindings_;
    std::chrono::time_point<std::chrono::steady_clock> timestamp_;
    std::optional<int64_t> timeout_;
    std::optional<int64_t> recursionDepth_;
    EntryCallback entryCallback_;
    ExitCallback exitCallback_;
    std::unique_ptr<class Timebox> timebox_;
    // Runtime bounds of another frame, used when this frame has none of its
    // own (see shareRuntimeBounds)
    class Timebox* sharedTimebox_ = nullptr;

  public:
    bool isParallelCall = false;

  public:
    // Constructors
    Frame();
    Frame(std::shared_ptr<Frame> parent);

    // Variable binding and lookup
    void bind(const std::string& name, const std::any& value);
    std::any lookup(const std::string& name) const;

    // Drops every binding held by this frame. Used at the end of an
    // evaluation to break the shared_ptr cycles that closures form with the
    // frames they capture.
    void clearBindings();

    // Runtime bounds. Either bound may be left unset (std::nullopt) to leave
    // that guardrail disabled.
    void setRuntimeBounds(std::optional<int64_t> timeout,
                          std::optional<int64_t> maxRecursionDepth);

    // Evaluation callbacks
    void setEvaluateEntryCallback(EntryCallback callback);
    void setEvaluateExitCallback(ExitCallback callback);

    // Parent access
    const std::shared_ptr<Frame>& getParent() const { return parent_; }

    // Runtime bounds set on this frame (see setRuntimeBounds) or shared with
    // it (see shareRuntimeBounds), or nullptr. Kept out of the bindings so that
    // a user variable cannot shadow it.
    class Timebox* getTimebox() const {
        return timebox_ ? timebox_.get() : sharedTimebox_;
    }

    // Uses the runtime bounds of another frame, which must outlive this
    // frame's use, when this frame has none of its own: e.g. an evaluation
    // frame that the runtime bounds callbacks of a bindings frame are copied
    // into, so that the bounds are found together with the callbacks
    void shareRuntimeBounds(const Frame& other) {
        sharedTimebox_ = other.getTimebox();
    }

    // Bindings access
    const nlohmann::ordered_map<std::string, std::any>& getBindings() const {
        return bindings_;
    }
};

/**
 * Function types for JSONata functions
 */
class JFunction {
  public:
    std::function<std::any(const Utils::JList&, const std::any&,
                           std::shared_ptr<Frame>)>
        implementation;
    std::shared_ptr<utils::Signature> signature;

    JFunction() = default;
    JFunction(std::function<std::any(const Utils::JList&, const std::any&,
                                     std::shared_ptr<Frame>)>
                  impl)
        : implementation(impl) {}

    virtual ~JFunction() = default;
};

/**
 * Main Jsonata evaluator class
 */
class Jsonata {
  public:
    // Constructors
    //
    // timeout/stack/sequence configure the optional evaluation guardrails
    // (D1012/D1011/D2015): timeout is a wall-clock limit in milliseconds,
    // stack limits the depth of the eval-apply cycle, and sequence limits the
    // length of any sequence (including intermediate sequences) created
    // during evaluation. Any may be left unset (std::nullopt) to leave that
    // guardrail disabled.
    explicit Jsonata(RegexEngine regexEngine = defaultRegexEngine(),
                     std::optional<int64_t> timeout = std::nullopt,
                     std::optional<int64_t> stack = std::nullopt,
                     std::optional<int64_t> sequence = std::nullopt);
    Jsonata(const std::string& jsonataExpression,
           RegexEngine regexEngine = defaultRegexEngine(),
           std::optional<int64_t> timeout = std::nullopt,
           std::optional<int64_t> stack = std::nullopt,
           std::optional<int64_t> sequence = std::nullopt);
    Jsonata(const Jsonata& other);  // Copy constructor for per-thread instances

    // Main evaluation methods (ordered JSON variants)
    nlohmann::ordered_json evaluate(const nlohmann::ordered_json& input);
    nlohmann::ordered_json evaluate(const nlohmann::ordered_json& input,
                                    std::shared_ptr<Frame> bindings);
    nlohmann::ordered_json evaluate(std::nullptr_t);
    nlohmann::ordered_json evaluate(std::nullptr_t,
                                    std::shared_ptr<Frame> bindings);

    // Main evaluation methods (unordered nlohmann::json variants)
    nlohmann::json evaluate(const nlohmann::json& input);
    nlohmann::json evaluate(const nlohmann::json& input,
                            std::shared_ptr<Frame> bindings);
    nlohmann::json evaluateUnordered(std::nullptr_t);
    nlohmann::json evaluateUnordered(std::nullptr_t,
                                     std::shared_ptr<Frame> bindings);
    std::any evaluate(std::shared_ptr<Parser::Symbol> expr,
                      const std::any& input,
                      std::shared_ptr<Frame> environment);

    // Environment access
    std::shared_ptr<Frame> getEnvironment() const;

    // Regex engine used to compile JSONata regex literals and dynamic
    // string patterns (e.g. for $match/$replace/$split).
    RegexEngine getRegexEngine() const { return regexEngine_; }

    // Factory methods
    static Jsonata jsonata(const std::string& expression,
                          RegexEngine regexEngine = defaultRegexEngine(),
                          std::optional<int64_t> timeout = std::nullopt,
                          std::optional<int64_t> stack = std::nullopt,
                          std::optional<int64_t> sequence = std::nullopt);

    // Instance methods (matching Java reference)
    std::shared_ptr<Frame> createFrame();
    std::shared_ptr<Frame> createFrame(
        std::shared_ptr<Frame> enclosingEnvironment);

    // Parse expression
    std::shared_ptr<Parser::Symbol> parse(const std::string& expression);

    // Debug helper
    std::shared_ptr<Parser::Symbol> getExpression() const {
        return expression_;
    }

    // Lambda function application support
    std::any apply(const std::any& lambda, const Utils::JList& args,
                   const std::any& input, std::shared_ptr<Frame> environment);
    std::any applyInner(const std::any& proc, const Utils::JList& args,
                        const std::any& input,
                        std::shared_ptr<Frame> environment);
    std::any applyProcedure(const std::any& proc, const Utils::JList& args);
    Utils::JList validateArguments(const std::any& signature,
                                   const Utils::JList& args,
                                   const std::any& context);

    // Partial application support (matching Java implementation)
    std::any partialApplyProcedure(std::shared_ptr<class Parser::Symbol> proc,
                                   const Utils::JList& args);
    std::any partialApplyNativeFunction(const std::any& native,
                                        const Utils::JList& args);
    std::any applyNativeFunction(std::shared_ptr<class Parser::Symbol> proc,
                                 std::shared_ptr<Frame> env);

    // Thread-local instances (matching Java implementation)
    static thread_local Jsonata* currentInstance_;
    // Owns the per-thread clone created by getPerThreadInstance(); ensures
    // deletion on thread exit and avoids manual cleanup.
    static thread_local std::unique_ptr<Jsonata> ownedInstance_;
    // Optional: explicitly clear the per-thread instance before thread exit.
    static void clearPerThreadInstance();

    std::shared_ptr<Frame> environment_;
    RegexEngine regexEngine_ = defaultRegexEngine();
    // Max sequence length guardrail (D2015), or std::nullopt for no limit
    std::optional<int64_t> sequence_;
    static thread_local std::shared_ptr<class Parser> currentParser_;
    static thread_local std::any tls_input_;
    static thread_local std::shared_ptr<Frame> tls_environment_;
    static Jsonata* getCurrentInstance();
    static std::shared_ptr<class Parser> getCurrentParser();
    Jsonata* getPerThreadInstance();

    // Public accessors for thread-local context (used by Functions)
    const std::any& getCurrentInput() const { return tls_input_; }
    std::shared_ptr<Frame> getCurrentEnvironment() const {
        return tls_environment_;
    }

    // Missing public API methods from Java
    void assign(const std::string& name, const std::any& value);
    void registerFunction(const std::string& name,
                          const JFunction& implementation);
    void registerFunction(
        const std::string& name,
        std::function<std::any(const Utils::JList&)> implementation);

    // Type-safe function registration overloads (equivalent to Java's Fn0<R>,
    // Fn1<A,R>, etc.)
    template <typename R>
    void registerFunction(const std::string& name,
                          std::function<R()> implementation);

    template <typename A, typename R>
    void registerFunction(const std::string& name,
                          std::function<R(A)> implementation);

    template <typename A, typename B, typename R>
    void registerFunction(const std::string& name,
                          std::function<R(A, B)> implementation);

    template <typename A, typename B, typename C, typename R>
    void registerFunction(const std::string& name,
                          std::function<R(A, B, C)> implementation);

    template <typename A, typename B, typename C, typename D, typename R>
    void registerFunction(const std::string& name,
                          std::function<R(A, B, C, D)> implementation);

  public:
    // Function-like detection (Java reference: line 1551)
    bool isFunctionLike(const std::any& o) const;

    // Input validation control
    bool isValidateInput() const;
    void setValidateInput(bool validateInput);

    // Error handling
    std::vector<std::exception_ptr> getErrors() const;

    // Utility methods
    static bool boolize(const std::any& value);

  public:
    static std::shared_ptr<Frame> getStaticFrame();
    static void initializeBuiltinFunctions(std::shared_ptr<Frame> frame);

    // New members for string constructor
    std::shared_ptr<Parser::Symbol> expression_;

    bool validateInput_ = false;
    std::vector<std::exception_ptr> errors_;
    int64_t timestamp_ = 0;

    // Current evaluation context is stored in thread-local variables

    // GroupEntry structure for object grouping (matches Java implementation)
    struct GroupEntry {
        std::any data;
        size_t exprIndex;
    };

    // Evaluates a subexpression of the evaluation in progress, sharing its
    // runtime bounds, so it costs nothing extra per node. Unlike the public
    // evaluate(ast, input, env), whose every call (e.g. from a native function)
    // starts its runtime bounds afresh, it is for the evaluator's own recursion
    // and $eval. With no evaluation in progress, it evaluates as a top-level
    // call.
    std::any evaluateInternal(std::shared_ptr<Parser::Symbol> expr,
                              const std::any& input,
                              std::shared_ptr<Frame> environment);

    // Core evaluation method
    std::any _evaluate(std::shared_ptr<Parser::Symbol> expr,
                       const std::any& input,
                       std::shared_ptr<Frame> environment);

    // Expression evaluation methods
    std::any evaluateLiteral(std::shared_ptr<Parser::Symbol> expr);
    std::any evaluateName(std::shared_ptr<Parser::Symbol> expr,
                          const std::any& input,
                          std::shared_ptr<Frame> environment);
    std::any evaluateVariable(std::shared_ptr<Parser::Symbol> expr,
                              const std::any& input,
                              std::shared_ptr<Frame> environment);
    std::any evaluateBinary(std::shared_ptr<Parser::Symbol> expr,
                            const std::any& input,
                            std::shared_ptr<Frame> environment);
    std::any evaluateUnary(std::shared_ptr<Parser::Symbol> expr,
                           const std::any& input,
                           std::shared_ptr<Frame> environment);
    std::any evaluateFunction(std::shared_ptr<Parser::Symbol> expr,
                              const std::any& input,
                              std::shared_ptr<Frame> environment);
    std::any evaluateFunctionWithContext(std::shared_ptr<Parser::Symbol> expr,
                                         const std::any& input,
                                         std::shared_ptr<Frame> environment,
                                         const std::any& applytoContext);
    std::any evaluateRegex(std::shared_ptr<Parser::Symbol> expr,
                           const std::any& input,
                           std::shared_ptr<Frame> environment);
    std::any evaluateWildcard(std::shared_ptr<Parser::Symbol> expr,
                              const std::any& input);
    std::any flatten(const std::any& arg, Utils::JList* flattened = nullptr);
    std::any evaluateFilter(std::shared_ptr<Parser::Symbol> predicate,
                            const std::any& input,
                            std::shared_ptr<Frame> environment);
    std::any evaluatePath(std::shared_ptr<Parser::Symbol> expr,
                          const std::any& input,
                          std::shared_ptr<Frame> environment);
    std::any evaluateCondition(std::shared_ptr<Parser::Symbol> expr,
                               const std::any& input,
                               std::shared_ptr<Frame> environment);
    std::any evaluateDescendant(std::shared_ptr<Parser::Symbol> expr,
                                const std::any& input,
                                std::shared_ptr<Frame> environment);
    void recurseDescendants(const std::any& input, Utils::JList& results);
    std::any evaluateApply(std::shared_ptr<Parser::Symbol> expr,
                           const std::any& input,
                           std::shared_ptr<Frame> environment);
    std::any evaluateRange(std::shared_ptr<Parser::Symbol> expr,
                           const std::any& input,
                           std::shared_ptr<Frame> environment);
    std::any evaluateBind(std::shared_ptr<Parser::Symbol> expr,
                          const std::any& input,
                          std::shared_ptr<Frame> environment);
    std::any evaluateLambda(std::shared_ptr<Parser::Symbol> expr,
                            const std::any& input,
                            std::shared_ptr<Frame> environment);
    std::any evaluateSort(std::shared_ptr<Parser::Symbol> expr,
                          const std::any& input,
                          std::shared_ptr<Frame> environment);
    std::any evaluateTransform(std::shared_ptr<Parser::Symbol> expr,
                               const std::any& input,
                               std::shared_ptr<Frame> environment);
    std::any evaluateParent(std::shared_ptr<Parser::Symbol> expr,
                            const std::any& input,
                            std::shared_ptr<Frame> environment);
    std::any evaluateBlock(std::shared_ptr<Parser::Symbol> expr,
                           const std::any& input,
                           std::shared_ptr<Frame> environment);

    // Binary operation evaluators
    std::any evaluateNumericExpression(const std::any& lhs, const std::any& rhs,
                                       const std::string& op);
    std::any evaluateComparisonExpression(const std::any& lhs,
                                          const std::any& rhs,
                                          const std::string& op);
    bool deepEquals(const std::any& lhs, const std::any& rhs);
    std::any evaluateEqualityExpression(const std::any& lhs,
                                        const std::any& rhs,
                                        const std::string& op);
    std::any evaluateBooleanExpression(const std::any& lhs,
                                       std::function<std::any()> rhs,
                                       const std::string& op);
    std::any evaluateStringConcat(const std::any& lhs, const std::any& rhs);
    std::any evaluateRangeExpression(const std::any& lhs, const std::any& rhs);
    std::any evaluateIncludesExpression(const std::any& lhs,
                                        const std::any& rhs);

    // Missing advanced evaluation methods from Java
    std::any evaluateStages(
        const std::vector<std::shared_ptr<Parser::Symbol>>& stages,
        const std::any& input, std::shared_ptr<Frame> environment);
    std::any evaluateStep(std::shared_ptr<Parser::Symbol> expr,
                          const std::any& input,
                          std::shared_ptr<Frame> environment,
                          bool lastStep = false);
    std::any evaluateTupleStep(std::shared_ptr<Parser::Symbol> expr,
                               const Utils::JList& input,
                               const std::optional<Utils::JList>& tupleBindings,
                               std::shared_ptr<Frame> environment);
    std::any evaluateGroupExpression(std::shared_ptr<Parser::Symbol> expr,
                                     const std::any& input,
                                     std::shared_ptr<Frame> environment);
    std::any evaluateTransformExpression(std::shared_ptr<Parser::Symbol> expr,
                                         const std::any& input,
                                         std::shared_ptr<Frame> environment);
    std::any evaluateApplyExpression(std::shared_ptr<Parser::Symbol> expr,
                                     const std::any& input,
                                     std::shared_ptr<Frame> environment);
    std::any evaluatePartialApplication(std::shared_ptr<Parser::Symbol> expr,
                                        const std::any& input,
                                        std::shared_ptr<Frame> environment);

    std::shared_ptr<Frame> createFrameFromTuple(
        std::shared_ptr<Frame> environment, const std::any& tupleAny);
    std::any reduceTupleStream(const std::any& tupleStream);

    // Conversion helpers between engine types and JSON
    // Ordered variants preserve insertion order using nlohmann::ordered_json
    static std::any orderedJsonToAny(const nlohmann::ordered_json& j);
    static nlohmann::ordered_json anyToOrderedJson(const std::any& value);
    // Unordered variants using nlohmann::json (key order may not be preserved)
    static std::any jsonToAny(const nlohmann::json& j);
    static nlohmann::json anyToJson(const std::any& value);

    // Error code mappings
    void initializeErrorCodes();

  private:
    // Creates a frame for use during evaluation. Unlike createFrame(), a
    // frame made while a top-level evaluate() call is in progress has its
    // bindings cleared when that call returns, which frees any closures
    // that refer back to it.
    std::shared_ptr<Frame> createEvaluationFrame(
        std::shared_ptr<Frame> enclosingEnvironment);
};

// Global static methods
std::any jsonata_evaluate(const std::string& expression, const std::any& input);

// Template implementations (must be in header for templates)

namespace detail {

// The number as a T. Throws std::bad_any_cast if it isn't a number, or if T can't
// hold it: 2.5 isn't an int, and -1 isn't an unsigned int.
template <typename T>
T toNumber(const std::any& arg) {
    using Limits = std::numeric_limits<T>;
    if (const T* number = std::any_cast<T>(&arg)) return *number;
    if (!Utils::isNumber(arg)) throw std::bad_any_cast();
    if constexpr (std::is_floating_point_v<T>) {
        const double number = Utils::toDouble(arg);
        if (std::isfinite(number) &&
            std::abs(number) > static_cast<long double>((Limits::max)())) {
            throw std::bad_any_cast();
        }
        return static_cast<T>(number);
    } else if (const double* real = std::any_cast<double>(&arg)) {
        const double end = std::ldexp(1.0, Limits::digits);
        const double start = Limits::is_signed ? -end : 0.0;
        // false for NaN
        if (!(*real >= start && *real < end &&
              *real == std::trunc(*real))) {
            throw std::bad_any_cast();
        }
        return static_cast<T>(*real);
    } else {
        const uint64_t* large = std::any_cast<uint64_t>(&arg);
        const int64_t integer = large ? 0 : Utils::toLong(arg);
        // The conversion back gives another value if it doesn't fit
        const T result =
            large ? static_cast<T>(*large) : static_cast<T>(integer);
        const bool fits =
            large ? result >= T{} && static_cast<uint64_t>(result) == *large
                  : (result < T{}) == (integer < 0) &&
                        static_cast<int64_t>(result) == integer;
        if (!fits) throw std::bad_any_cast();
        return result;
    }
}

// Throws T0410 for the argument at the index
[[noreturn]] void throwArgumentError(size_t index, const std::string& name);

// An argument of a function with typed parameters
template <typename A>
decltype(auto) typedArgument(const std::vector<std::any>& args, size_t index,
                             const std::string& name) {
    using T = std::remove_cv_t<std::remove_reference_t<A>>;
    try {
        if constexpr (std::is_arithmetic_v<T> && !std::is_same_v<T, bool>) {
            return toNumber<T>(args[index]);
        } else {
            return std::any_cast<A>(args[index]);
        }
    } catch (const std::bad_any_cast&) {
        throwArgumentError(index, name);
    }
}

}  // namespace detail

template <typename R>
void Jsonata::registerFunction(const std::string& name,
                               std::function<R()> implementation) {
    auto wrapper = [implementation](const std::vector<std::any>&) -> std::any {
        if constexpr (std::is_void_v<R>) {
            implementation();
            return std::any{};
        } else {
            return std::any(implementation());
        }
    };
    registerFunction(name, wrapper);
}

template <typename A, typename R>
void Jsonata::registerFunction(const std::string& name,
                               std::function<R(A)> implementation) {
    auto wrapper = [implementation,
                    name](const std::vector<std::any>& args) -> std::any {
        if (args.empty()) {
            throw JException("S0410", -1,
                             "Function " + name + " expects 1 argument, got 0");
        }
        A arg = detail::typedArgument<A>(args, 0, name);
        if constexpr (std::is_void_v<R>) {
            implementation(arg);
            return std::any{};
        } else {
            return std::any(implementation(arg));
        }
    };
    registerFunction(name, wrapper);
}

template <typename A, typename B, typename R>
void Jsonata::registerFunction(const std::string& name,
                               std::function<R(A, B)> implementation) {
    auto wrapper = [implementation,
                    name](const std::vector<std::any>& args) -> std::any {
        if (args.size() < 2) {
            throw JException("S0410", -1,
                             "Function " + name + " expects 2 arguments, got " +
                                 std::to_string(args.size()));
        }
        A arg1 = detail::typedArgument<A>(args, 0, name);
        B arg2 = detail::typedArgument<B>(args, 1, name);
        if constexpr (std::is_void_v<R>) {
            implementation(arg1, arg2);
            return std::any{};
        } else {
            return std::any(implementation(arg1, arg2));
        }
    };
    registerFunction(name, wrapper);
}

template <typename A, typename B, typename C, typename R>
void Jsonata::registerFunction(const std::string& name,
                               std::function<R(A, B, C)> implementation) {
    auto wrapper = [implementation,
                    name](const std::vector<std::any>& args) -> std::any {
        if (args.size() < 3) {
            throw JException("S0410", -1,
                             "Function " + name + " expects 3 arguments, got " +
                                 std::to_string(args.size()));
        }
        A arg1 = detail::typedArgument<A>(args, 0, name);
        B arg2 = detail::typedArgument<B>(args, 1, name);
        C arg3 = detail::typedArgument<C>(args, 2, name);
        if constexpr (std::is_void_v<R>) {
            implementation(arg1, arg2, arg3);
            return std::any{};
        } else {
            return std::any(implementation(arg1, arg2, arg3));
        }
    };
    registerFunction(name, wrapper);
}

template <typename A, typename B, typename C, typename D, typename R>
void Jsonata::registerFunction(const std::string& name,
                               std::function<R(A, B, C, D)> implementation) {
    auto wrapper = [implementation,
                    name](const std::vector<std::any>& args) -> std::any {
        if (args.size() < 4) {
            throw JException("S0410", -1,
                             "Function " + name + " expects 4 arguments, got " +
                                 std::to_string(args.size()));
        }
        A arg1 = detail::typedArgument<A>(args, 0, name);
        B arg2 = detail::typedArgument<B>(args, 1, name);
        C arg3 = detail::typedArgument<C>(args, 2, name);
        D arg4 = detail::typedArgument<D>(args, 3, name);
        if constexpr (std::is_void_v<R>) {
            implementation(arg1, arg2, arg3, arg4);
            return std::any{};
        } else {
            return std::any(implementation(arg1, arg2, arg3, arg4));
        }
    };
    registerFunction(name, wrapper);
}

}  // namespace jsonata
