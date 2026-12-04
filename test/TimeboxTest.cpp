#include <gtest/gtest.h>
#include <jsonata/JException.h>
#include <jsonata/Jsonata.h>

#include <any>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <nlohmann/json.hpp>
#include <thread>

namespace jsonata {

namespace {

std::string errorOf(Jsonata& expr, const nlohmann::ordered_json& input) {
    try {
        expr.evaluate(input);
    } catch (const JException& e) {
        return e.getError();
    }
    return "";
}

// Not a tail call, so each level of recursion adds to the depth
const char* kRecursion =
    "($f := function($n) { $n = 0 ? $wait() : 1 + $f($n - 1) }; $f(n))";
const char* kRecursionToInner =
    "($f := function($n) { $n = 0 ? $inner() : 1 + $f($n - 1) }; $f(n))";

}  // namespace

TEST(TimeboxTest, timeoutStartsAtEvaluate) {
    Jsonata expr("1 + 1", defaultRegexEngine(), 100, std::nullopt);
    EXPECT_EQ(expr.evaluate(nullptr).get<int64_t>(), 2);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    EXPECT_EQ(expr.evaluate(nullptr).get<int64_t>(), 2);
}

TEST(TimeboxTest, timeoutStartsAtEvaluateWithFrame) {
    Jsonata expr("1 + 1");
    auto frame = expr.createFrame();
    frame->setRuntimeBounds(100, std::nullopt);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    EXPECT_EQ(expr.evaluate(nullptr, frame).get<int64_t>(), 2);
}

TEST(TimeboxTest, timeoutStartsAtEvaluateOfParsedExpression) {
    Jsonata expr(defaultRegexEngine(), 100, std::nullopt);
    auto ast = expr.parse("1 + 1");
    auto env = expr.getEnvironment();
    EXPECT_EQ(std::any_cast<int64_t>(expr.evaluate(ast, std::any{}, env)), 2);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    EXPECT_EQ(std::any_cast<int64_t>(expr.evaluate(ast, std::any{}, env)), 2);
}

TEST(TimeboxTest, depthResetsAfterErrorOfParsedExpression) {
    Jsonata expr(defaultRegexEngine(), std::nullopt, 50);
    const char* recursion =
        "($f := function($n) { $n = 0 ? 0 : 1 + $f($n - 1) }; $f(%d))";
    char deep[128];
    char shallow[128];
    snprintf(deep, sizeof(deep), recursion, 1000);
    snprintf(shallow, sizeof(shallow), recursion, 1);
    auto deepAst = expr.parse(deep);
    auto shallowAst = expr.parse(shallow);
    auto env = expr.getEnvironment();
    for (int i = 0; i < 3; i++) {
        try {
            expr.evaluate(deepAst, std::any{}, env);
            FAIL() << "Expected JException D1011";
        } catch (const JException& e) {
            EXPECT_EQ(e.getError(), "D1011");
        }
    }
    EXPECT_EQ(std::any_cast<int64_t>(expr.evaluate(shallowAst, std::any{}, env)),
              1);
}

TEST(TimeboxTest, userBindingNamedLikeInternalState) {
    Jsonata expr("$__timebox", defaultRegexEngine(), 100, std::nullopt);
    auto frame = expr.createFrame();
    frame->bind("__timebox", int64_t(42));
    EXPECT_EQ(expr.evaluate(nullptr, frame).get<int64_t>(), 42);
    // the user's variable does not hide the bounds: each evaluation still
    // starts its own clock
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    EXPECT_EQ(expr.evaluate(nullptr, frame).get<int64_t>(), 42);
}

TEST(TimeboxTest, nestedParsedExpressionStartsItsOwnTimeout) {
    // parse before constructing the outer expression, which replaces the
    // thread's current parser
    Jsonata inner(defaultRegexEngine(), 100, std::nullopt);
    auto innerAst = inner.parse("1 + 1");
    Jsonata outer("$inner()");
    outer.registerFunction<int64_t>("inner", [&]() {
        return std::any_cast<int64_t>(
            inner.evaluate(innerAst, std::any{}, inner.getEnvironment()));
    });
    EXPECT_EQ(outer.evaluate(nullptr).get<int64_t>(), 2);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    EXPECT_EQ(outer.evaluate(nullptr).get<int64_t>(), 2);
}

TEST(TimeboxTest, nestedParsedExpressionDepthResetsAfterError) {
    Jsonata inner(defaultRegexEngine(), std::nullopt, 50);
    auto deepAst = inner.parse(
        "($f := function($n) { $n = 0 ? 0 : 1 + $f($n - 1) }; $f(1000))");
    auto shallowAst = inner.parse(
        "($f := function($n) { $n = 0 ? 0 : 1 + $f($n - 1) }; $f(1))");
    Jsonata outer("$inner()");
    std::string deepError;
    outer.registerFunction<int64_t>("inner", [&]() {
        try {
            inner.evaluate(deepAst, std::any{}, inner.getEnvironment());
        } catch (const JException& e) {
            deepError = e.getError();
        }
        return std::any_cast<int64_t>(
            inner.evaluate(shallowAst, std::any{}, inner.getEnvironment()));
    });
    EXPECT_EQ(outer.evaluate(nullptr).get<int64_t>(), 1);
    EXPECT_EQ(deepError, "D1011");
}

TEST(TimeboxTest, nestedEvaluationWithSameBoundsRestoresDepthAfterError) {
    Jsonata outer("$inner() + 1", defaultRegexEngine(), std::nullopt, 50);
    auto deepAst = outer.parse(
        "($f := function($n) { $n = 0 ? 0 : 1 + $f($n - 1) }; $f(1000))");
    std::string deepError;
    outer.registerFunction<int64_t>("inner", [&]() {
        // a nested evaluation with the enclosing evaluation's own bounds
        try {
            outer.evaluate(deepAst, std::any{}, outer.getEnvironment());
        } catch (const JException& e) {
            deepError = e.getError();
        }
        return int64_t(1);
    });
    // the depth of the failed nested evaluation is not left on this one
    EXPECT_EQ(outer.evaluate(nullptr).get<int64_t>(), 2);
    EXPECT_EQ(deepError, "D1011");
}

TEST(TimeboxTest, timeoutCoversTailCallsOfFunctionAppliedOutsideEvaluation) {
    // A function obtained from a parsed expression and applied afterwards,
    // outside any evaluation: its tail calls run in apply()'s trampoline, and
    // the timeout covers all of them (200000 tail calls take far longer than
    // 100ms)
    Jsonata evaluator(defaultRegexEngine(), 100, std::nullopt);
    auto env = evaluator.getEnvironment();
    auto fn = evaluator.evaluate(
        evaluator.parse(
            "($f := function($n) { $n = 0 ? 0 : $f($n - 1) }; $f)"),
        std::any{}, env);
    try {
        evaluator.apply(fn, Utils::JList{int64_t(200000)}, std::any{}, env);
        FAIL() << "Expected JException D1012";
    } catch (const JException& e) {
        EXPECT_EQ(e.getError(), "D1012");
    }
}

TEST(TimeboxTest, nestedEvaluationFindsBoundsOfBindingsFrame) {
    // the bounds are set only on the bindings frame; each evaluation needs a
    // depth of about 35, so together they exceed 50
    Jsonata expr(kRecursionToInner);
    auto ast = expr.parse(
        "($g := function($n) { $n = 0 ? 0 : 1 + $g($n - 1) }; $g(10))");
    auto frame = expr.createFrame();
    frame->setRuntimeBounds(std::nullopt, 50);
    expr.registerFunction(
        "inner", JFunction([&](const Utils::JList&, const std::any&,
                               std::shared_ptr<Frame> env) -> std::any {
            // a native function evaluating a parsed expression in the frame
            // it was called from
            return expr.evaluate(ast, std::any{}, env);
        }));
    EXPECT_EQ(expr.evaluate(nlohmann::ordered_json{{"n", 10}}, frame)
                  .get<int64_t>(),
              20);
}

TEST(TimeboxTest, timeoutStillEnforced) {
    Jsonata expr("$wait()", defaultRegexEngine(), 100, std::nullopt);
    expr.registerFunction<int64_t>("wait", []() {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        return int64_t(0);
    });
    EXPECT_EQ(errorOf(expr, nullptr), "D1012");
}

TEST(TimeboxTest, timeoutResetsAfterTimeout) {
    Jsonata expr("slow ? $wait() : 1", defaultRegexEngine(), 100,
                 std::nullopt);
    expr.registerFunction<int64_t>("wait", []() {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        return int64_t(0);
    });
    EXPECT_EQ(errorOf(expr, {{"slow", true}}), "D1012");
    EXPECT_EQ(expr.evaluate(nlohmann::ordered_json{{"slow", false}})
                  .get<int64_t>(),
              1);
}

TEST(TimeboxTest, depthResetsAfterError) {
    Jsonata expr(kRecursion, defaultRegexEngine(), std::nullopt, 50);
    expr.registerFunction<int64_t>("wait", []() { return int64_t(0); });
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ(errorOf(expr, {{"n", 1000}}), "D1011");
    }
    EXPECT_EQ(expr.evaluate(nlohmann::ordered_json{{"n", 1}}).get<int64_t>(),
              1);
}

TEST(TimeboxTest, concurrentEvaluationsDoNotShareDepth) {
    // each evaluation needs a depth of about 35, so together they exceed 50
    Jsonata expr(kRecursion, defaultRegexEngine(), std::nullopt, 50);
    std::mutex mutex;
    std::condition_variable cv;
    bool started = false;
    bool released = false;
    std::atomic<bool> first{true};
    expr.registerFunction<int64_t>("wait", [&]() {
        if (first.exchange(false)) {
            std::unique_lock<std::mutex> lock(mutex);
            started = true;
            cv.notify_all();
            cv.wait_for(lock, std::chrono::seconds(5),
                        [&] { return released; });
        }
        return int64_t(0);
    });

    int64_t other = -1;
    std::string otherError;
    std::thread t([&] {
        try {
            other = expr.evaluate(nlohmann::ordered_json{{"n", 10}})
                        .get<int64_t>();
        } catch (const JException& e) {
            otherError = e.getError();
        }
    });
    bool otherStarted;
    {
        std::unique_lock<std::mutex> lock(mutex);
        otherStarted = cv.wait_for(lock, std::chrono::seconds(5),
                                   [&] { return started; });
    }
    // not fatal: the other thread must be released and joined either way
    EXPECT_TRUE(otherStarted);
    // the other thread is paused partway down its recursion; this
    // evaluation must not count that thread's depth against its own limit
    std::string error = otherStarted ? errorOf(expr, {{"n", 10}}) : "";
    {
        std::lock_guard<std::mutex> lock(mutex);
        released = true;
    }
    cv.notify_all();
    t.join();
    EXPECT_EQ(error, "");
    EXPECT_EQ(otherError, "");
    EXPECT_EQ(other, 10);
}

}  // namespace jsonata
