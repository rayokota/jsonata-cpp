#include <gtest/gtest.h>
#include <jsonata/Jsonata.h>
#include <nlohmann/json.hpp>
#include <jsonata/JException.h>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

namespace jsonata {

class ParseIntegerTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Setup code if needed
    }

    void TearDown() override {
        // Cleanup code if needed
    }
};

TEST_F(ParseIntegerTest, parseIntegerNoError) {
    Jsonata expr("$parseInteger('xyz','000')");
    auto res = expr.evaluate(nullptr);
    // Should return null for invalid input
    EXPECT_TRUE(res.is_null());
}

TEST_F(ParseIntegerTest, DISABLED_parseIntegerError) {
    // The following test throws an error in the jsonata-js reference,
    // but DecimalFormat allows this format (plan is not to fix):
    // This test is disabled as in the Java version
    
    EXPECT_THROW({
        Jsonata expr("$parseInteger('000','xyz')");
        auto res = expr.evaluate(nullptr);
        EXPECT_TRUE(res.is_null());
    }, std::exception);
}

TEST_F(ParseIntegerTest, parseIntegerGroupingSeparators) {
    const std::vector<std::tuple<std::string, std::string, long long>> cases = {
        {"1.234", "#.##0", 1234},
        {"1,234", "#,##0", 1234},
        {"1 234", "# ##0", 1234},
        {"1:234", "#:##0", 1234},
        {"1*234", "#*##0", 1234},
        {"1,234,567", "#,##0", 1234567},
        {"1.234.567", "#.##0", 1234567},
        {"-1.234", "#.##0", -1234},
        {"12.34.5", "0.00.0", 12345},
        {"1.234th", "#.##0;o", 1234},
        {"12th", "0;o", 12},
        {"1😀234", "#😀##0", 1234},
        {"١٬٢٣٤", "#٬##٠", 1234},
        {"42", "٠", 42}};
    for (const auto& [value, picture, expected] : cases) {
        Jsonata expr("$parseInteger('" + value + "', '" + picture + "')");
        const auto result = expr.evaluate(nullptr);
        ASSERT_TRUE(result.is_number()) << picture;
        EXPECT_EQ(result.get<long long>(), expected) << picture;
    }
}

TEST_F(ParseIntegerTest, parseIntegerLetters) {
    const std::vector<std::pair<std::string, long long>> cases = {
        {"A", 1}, {"AB", 28}, {"ZZZ", 18278}, {"ZZZZZZZZZZZZ", 99246114928149462LL}};
    for (const auto& c : cases) {
        Jsonata expr("$parseInteger('" + c.first + "', 'A')");
        EXPECT_EQ(expr.evaluate(nullptr).get<long long>(), c.second) << c.first;
    }
    // too large for an integer
    for (const size_t length : {14, 15, 1000}) {
        Jsonata expr("$parseInteger('" + std::string(length, 'z') + "', 'a')");
        EXPECT_TRUE(expr.evaluate(nullptr).is_null()) << length;
    }
}

} // namespace jsonata
