#include <gtest/gtest.h>
#include <jsonata/JException.h>
#include <jsonata/Jsonata.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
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
    {
        std::unique_lock<std::mutex> lock(mutex);
        ASSERT_TRUE(cv.wait_for(lock, std::chrono::seconds(5),
                                [&] { return started; }));
    }
    // the other thread is paused partway down its recursion; this
    // evaluation must not count that thread's depth against its own limit
    std::string error = errorOf(expr, {{"n", 10}});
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
