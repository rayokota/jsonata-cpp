#include <gtest/gtest.h>
#include <jsonata/Functions.h>
#include <jsonata/Jsonata.h>
#include <nlohmann/json.hpp>
#include <jsonata/JException.h>
#include <any>
#include <cstdint>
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

TEST_F(ParseIntegerTest, parseIntegerInvalidUtf8) {
    // must not read past the end of the text
    for (const std::string value : {"12\xD9", "12\xFF", "12\xF0\x9F"}) {
        EXPECT_EQ(std::any_cast<int64_t>(Functions::parseInteger(value, "0")), 12);
    }
}

TEST_F(ParseIntegerTest, parseIntegerWordsAndRoman) {
    const std::vector<std::tuple<std::string, std::string, double>> cases = {
        {"twenty-one", "w", 21},
        {"Twenty-One", "w", 21},
        {"TWENTY-ONE", "W", 21},
        {"one thousand, two hundred and three", "w", 1203},
        {"three billion trillion", "w", 3e21},
        {"XII", "I", 12},
        {"xii", "i", 12}};
    for (const auto& [value, picture, expected] : cases) {
        Jsonata expr("$parseInteger('" + value + "', '" + picture + "')");
        const auto result = expr.evaluate(nullptr);
        ASSERT_TRUE(result.is_number()) << value;
        EXPECT_EQ(result.get<double>(), expected) << value;
    }
    const std::vector<std::pair<std::string, std::string>> invalid = {
        {"hello", "w"}, {"twelve apples", "w"}, {"-twelve", "w"},
        {"", "w"},      {"-XII", "I"},          {"XIIfoo", "I"},
        {"xii", "I"}};
    for (const auto& [value, picture] : invalid) {
        Jsonata expr("$parseInteger('" + value + "', '" + picture + "')");
        EXPECT_TRUE(expr.evaluate(nullptr).is_null()) << value;
    }
}

TEST_F(ParseIntegerTest, formatIntegerSeparatorsAndRoman) {
    const std::vector<std::tuple<std::string, std::string, std::string>> cases = {
        {"2783", "#٬##٠", "٢٬٧٨٣"},
        {"1234567", "#٬##٠", "١٬٢٣٤٬٥٦٧"},
        {"1234567", "##٬##٬##٠", "١٢٬٣٤٬٥٦٧"},
        {"123", "##,##,##0", "123"},
        {"12345", "##,##,##0", "12,345"},
        {"1994", "I", "MCMXCIV"},
        {"10000001", "I", "10000001"},
        {"-2000000000", "i", "-2000000000"}};
    for (const auto& [value, picture, expected] : cases) {
        Jsonata expr("$formatInteger(" + value + ", '" + picture + "')");
        EXPECT_EQ(expr.evaluate(nullptr).get<std::string>(), expected) << value;
    }
    Jsonata expr("$length($formatInteger(10000000, 'I'))");
    EXPECT_EQ(expr.evaluate(nullptr).get<int64_t>(), 10000);
}

TEST_F(ParseIntegerTest, integersBeyondInt64) {
    const std::vector<std::tuple<std::string, std::string, double>> cases = {
        {"99999999999999999999", "0", 1e20},
        {"-99999999999999999999", "0", -1e20},
        {" 150,000,000,000,000,000,000", "#,##0", 1.5e20},
        {"99999999999999999999e5", "0", 1e20},
        {"9223372036854775807", "0", 9223372036854775807.0}};
    for (const auto& [value, picture, expected] : cases) {
        Jsonata expr("$parseInteger('" + value + "', '" + picture + "')");
        const auto result = expr.evaluate(nullptr);
        ASSERT_TRUE(result.is_number()) << value;
        EXPECT_EQ(result.get<double>(), expected) << value;
    }
    // larger than any double
    EXPECT_FALSE(Functions::parseInteger(std::string(400, '9'), "0").has_value());

    Jsonata letters("$formatInteger(1e19, 'A')");
    EXPECT_EQ(letters.evaluate(nullptr).get<std::string>(), "CZTMZYGCWNYOQK");
}

TEST_F(ParseIntegerTest, parseIntegerOrdinalModifier) {
    const std::vector<std::tuple<std::string, std::string, int64_t>> cases = {
        {"twenty-first", "w;o", 21},
        {"twenty-first", "w;o(-er)", 21},
        {"AB", "A;o(-er)", 28},
        {"XII", "I;o(-er)", 12},
        {"12th", "0;o(-en)", 12},
        {"1,234", "#,##0;c", 1234}};
    for (const auto& [value, picture, expected] : cases) {
        Jsonata expr("$parseInteger('" + value + "', '" + picture + "')");
        EXPECT_EQ(expr.evaluate(nullptr), expected) << picture;
    }
}

} // namespace jsonata
