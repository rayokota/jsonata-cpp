#include <gtest/gtest.h>
#include <jsonata/Functions.h>
#include <jsonata/Jsonata.h>

#include <cfenv>
#include <limits>
#include <nlohmann/json.hpp>
#include <string>
#include <tuple>
#include <vector>

namespace jsonata {

// Values that come from the JSON input rather than from the expression
class JsonInputTest : public ::testing::Test {
protected:
    // {expression, input, expected result}
    using Cases = std::vector<std::tuple<std::string, std::string, std::string>>;

    static void check(const Cases& cases) {
        for (const auto& [text, input, expected] : cases) {
            Jsonata expr(text);
            EXPECT_EQ(expr.evaluate(nlohmann::ordered_json::parse(input)),
                      nlohmann::ordered_json::parse(expected))
                << text << " with " << input;
        }
    }
};

TEST_F(JsonInputTest, integersAboveInt64) {
    check({{"x", R"({"x": 18446744073709551615})", "18446744073709551616.0"},
           {"x", R"({"x": 9223372036854775808})", "9223372036854775808.0"},
           {"x", R"({"x": 9223372036854775807})", "9223372036854775807"},
           {"x", R"({"x": -9223372036854775808})", "-9223372036854775808"},
           {"x > 0", R"({"x": 10000000000000000000})", "true"},
           {"$string(x)", R"({"x": 10000000000000000000})",
            R"("10000000000000000000")"},
           {"$formatInteger(x, '#,##0')", R"({"x": 10000000000000000000})",
            R"("10,000,000,000,000,000,000")"},
           {"x[id = 10000000000000000000].a",
            R"({"x": [{"id": 10000000000000000000, "a": 1}, {"id": 1}]})",
            "1"}});
}

TEST_F(JsonInputTest, integersAboveInt64InUnorderedJson) {
    Jsonata expr("x > 0");
    EXPECT_EQ(expr.evaluate(nlohmann::json::parse(
                  R"({"x": 18446744073709551615})")),
              true);
}

TEST_F(JsonInputTest, emptyArrays) {
    const std::string x = R"({"x": []})";
    check({{"x", x, "[]"},
           {"$.x", x, "[]"},
           {"{'a': x}", x, R"({"a": []})"},
           {"$exists(x)", x, "true"},
           {"x = []", x, "true"},
           {"$string(x)", x, R"("[]")"},
           {"$type(x)", x, R"("array")"},
           {"$count(x)", x, "0"},
           {"$append(x, 1)", x, "[1]"},
           {"x & 'a'", x, R"("[]a")"},
           {"($v := x; $v)", x, "[]"},
           {"x.y", R"({"x": {"y": []}})", "[]"},
           {"x.y", R"({"x": [{"y": []}]})", "[]"},
           // an empty sequence is still nothing
           {"$exists(x.y)", x, "false"},
           {"$exists(x[0])", x, "false"},
           {"$exists(x.y)", R"({"x": [{"y": []}, {"y": []}]})", "false"},
           {"$exists(x[$ > 1])", R"({"x": [1]})", "false"}});
}

TEST_F(JsonInputTest, transformWithEmptyArrays) {
    check({{"$ ~> |a|{'z': 1}|", R"({"a": {"x": []}})",
            R"({"a": {"x": [], "z": 1}})"},
           {"$ ~> |a|{}, 'y'|", R"({"a": {"x": [], "y": 1}})",
            R"({"a": {"x": []}})"}});
}

TEST_F(JsonInputTest, sumOfEmptyArray) {
    check({{"$sum([])", "{}", "0"},
           {"$sum(x)", R"({"x": []})", "0"},
           {"$exists($sum(x))", "{}", "false"},
           {"$sum(x)", R"({"x": 5})", "5"},
           {"$sum(x)", R"({"x": [1, 2.5]})", "3.5"},
           {"$exists($max([]))", "{}", "false"},
           {"$exists($average([]))", "{}", "false"}});
}

TEST_F(JsonInputTest, formatLargeNumbers) {
    check({{"$formatNumber(x, '#,##0.00')", R"({"x": 8640000000000002})",
            R"("8,640,000,000,000,002.00")"},
           {"$formatNumber(x, '#,##0.00')", R"({"x": -8640000000000002})",
            R"("-8,640,000,000,000,002.00")"},
           {"$formatNumber(x, '0')", R"({"x": 9223372036854775808})",
            R"("9223372036854776000")"},
           {"$formatNumber(x, '#,##0.00')", R"({"x": 1e21})",
            R"("1,000,000,000,000,000,000,000.00")"},
           {"$formatNumber(x, '0.00')", R"({"x": 1.005})", R"("1.00")"},
           {"$formatNumber(x, '0.0')", R"({"x": 123456789012.96})",
            R"("123456789013.0")"}});
}

TEST_F(JsonInputTest, formatBaseRoundsTheRadix) {
    check({{"$formatBase(5, x)", R"({"x": 1.5})", R"("101")"},
           {"$formatBase(5, x)", R"({"x": 2.5})", R"("101")"},
           {"$formatBase(5, x)", R"({"x": 3.5})", R"("11")"},
           {"$formatBase(1295, x)", R"({"x": 35.5})", R"("zz")"},
           {"$formatBase(1295, x)", R"({"x": 36.5})", R"("zz")"}});
    for (const char* radix : {"1.4", "36.6", "-2", "1e300"}) {
        EXPECT_THROW(Jsonata("$formatBase(5, x)")
                         .evaluate(nlohmann::ordered_json{
                             {"x", nlohmann::ordered_json::parse(radix)}}),
                     JException)
            << radix;
    }
}

TEST_F(JsonInputTest, formatBaseIgnoresTheRoundingMode) {
    const int mode = std::fegetround();
    std::fesetround(FE_UPWARD);
    const auto result = Functions::formatBase(5, 2.5);
    std::fesetround(mode);
    EXPECT_EQ(result, "101");
}

TEST_F(JsonInputTest, distinctComparesAllIntegerTypesExactly) {
    const auto count = [](const Utils::JList& values) {
        return Utils::arrayify(Functions::distinct(values)).size();
    };
    EXPECT_EQ(count({9007199254740992LL, 9007199254740993LL}), 2u);
    EXPECT_EQ(count({9007199254740992ULL, 9007199254740993ULL}), 2u);
    EXPECT_EQ(count({int64_t{9007199254740992}, uint64_t{9007199254740993}}), 2u);
    EXPECT_EQ(count({int64_t{-1}, std::numeric_limits<uint64_t>::max()}), 2u);
    EXPECT_EQ(count({1L, 1LL, 1, 1u, uint64_t{1}, 1.0}), 1u);
}

TEST_F(JsonInputTest, distinctComparesValues) {
    check({{"$distinct(x)", R"({"x": [true, 1, 1.0, 0, false, true, 0.0]})",
            "[true, 1, 0, false]"},
           {"$distinct(x)", R"({"x": [[1], [1.0], [true], [1, 2]]})",
            "[[1], [true], [1, 2]]"},
           {"$distinct(x)", R"({"x": [{"v": [1]}, {"v": [true]}, {"v": [1.0]}]})",
            R"([{"v": [1]}, {"v": [true]}])"},
           {"$distinct(x)", R"({"x": [[], {}, [], {}, null, null]})",
            "[[], {}, null]"},
           // Large integers are compared exactly
           {"$distinct(x)", R"({"x": [9007199254740992, 9007199254740993]})",
            "[9007199254740992, 9007199254740993]"}});
}

TEST_F(JsonInputTest, formatBaseOfLargeNumbers) {
    check({{"$formatBase(x, 16)", R"({"x": 18446744073709551615})",
            R"("10000000000000000")"},
           {"$formatBase(x, 16)", R"({"x": 1e19})", R"("8ac7230489e80000")"},
           {"$formatBase(x, 2)", R"({"x": -9223372036854775808})",
            "\"-1" + std::string(63, '0') + "\""},
           {"$formatBase(x)", R"({"x": 1e19})", R"("10000000000000000000")"},
           {"$formatBase(x, 36)", R"({"x": 1295})", R"("zz")"},
           {"$formatBase(x, 2)", R"({"x": -2.5})", R"("-10")"},
           {"$formatBase(x, 2)", R"({"x": 0})", R"("0")"}});
}

} // namespace jsonata
