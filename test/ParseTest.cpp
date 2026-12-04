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

TEST(ParseTest, parseWithCopiedInstance) {
    Jsonata expr = Jsonata::jsonata("1");
    EXPECT_EQ(parseAndEvaluate(expr, "1 + 1"), 2);
}

TEST(ParseTest, parseAfterAnotherInstanceIsConstructed) {
    Jsonata expr(defaultRegexEngine());
    // constructing another instance creates (and destroys) another parser
    { Jsonata other("1"); }
    EXPECT_EQ(parseAndEvaluate(expr, "1 + 1"), 2);
}

TEST(ParseTest, parseRepeatedly) {
    Jsonata expr("1");
    EXPECT_EQ(parseAndEvaluate(expr, "1 + 1"), 2);
    EXPECT_EQ(parseAndEvaluate(expr, "2 * 3"), 6);
}

}  // namespace jsonata
