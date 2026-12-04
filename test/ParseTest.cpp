#include <gtest/gtest.h>
#include <jsonata/Jsonata.h>

#include <any>
#include <cstdint>

namespace jsonata {

namespace {

int64_t parseAndEvaluate(Jsonata& expr, const std::string& expression) {
    auto ast = expr.parse(expression);
    return std::any_cast<int64_t>(
        expr.evaluate(ast, std::any{}, expr.getEnvironment()));
}

}  // namespace

TEST(ParseTest, parseWithRegexEngineConstructor) {
    Jsonata expr(defaultRegexEngine());
    EXPECT_EQ(parseAndEvaluate(expr, "1 + 1"), 2);
}

TEST(ParseTest, parseWithExpressionConstructor) {
    Jsonata expr("1");
    EXPECT_EQ(parseAndEvaluate(expr, "1 + 1"), 2);
}

TEST(ParseTest, parseWithFactoryInstance) {
    Jsonata expr = Jsonata::jsonata("1");
    EXPECT_EQ(parseAndEvaluate(expr, "1 + 1"), 2);
}

TEST(ParseTest, parseWithCopiedInstance) {
    Jsonata original("1");
    Jsonata copy(original);
    EXPECT_EQ(parseAndEvaluate(copy, "1 + 1"), 2);
}

TEST(ParseTest, parseAfterAnotherInstanceIsConstructed) {
    Jsonata expr(defaultRegexEngine());
    // constructing another instance creates (and destroys) another parser
    { Jsonata other("1"); }
    EXPECT_EQ(parseAndEvaluate(expr, "1 + 1"), 2);
}

TEST(ParseTest, parsedExpressionEvaluatesAsItsOwnInstance) {
    Jsonata expr(defaultRegexEngine());
    Jsonata* evaluatedAs = nullptr;
    expr.registerFunction<int64_t>("probe", [&]() {
        evaluatedAs = Jsonata::getCurrentInstance();
        return int64_t(1);
    });
    // constructing another instance makes it the thread's current instance
    Jsonata other(defaultRegexEngine());
    EXPECT_EQ(parseAndEvaluate(expr, "$probe()"), 1);
    EXPECT_EQ(evaluatedAs, &expr);
}

TEST(ParseTest, parseRepeatedly) {
    Jsonata expr("1");
    EXPECT_EQ(parseAndEvaluate(expr, "1 + 1"), 2);
    EXPECT_EQ(parseAndEvaluate(expr, "2 * 3"), 6);
}

}  // namespace jsonata
