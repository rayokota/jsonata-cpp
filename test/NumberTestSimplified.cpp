#include <gtest/gtest.h>
#include <jsonata/Jsonata.h>
#include <nlohmann/json.hpp>
#include <jsonata/Utils.h>
#include <jsonata/JException.h>

namespace jsonata {

class NumberTest : public ::testing::Test {
protected:
    void SetUp() override {}
    void TearDown() override {}
};

TEST_F(NumberTest, DISABLED_testDouble) {
    Jsonata expr1("x");
    auto data = nlohmann::ordered_json::parse(R"({"x": 1.0})");
    auto res = expr1.evaluate(data);
    ASSERT_TRUE(!res.is_null());
    ASSERT_TRUE(res.is_number());
    EXPECT_EQ(static_cast<int>(res.get<double>()), 1);
}

TEST_F(NumberTest, testDouble2) {
    Jsonata expr1("x+0");
    auto data = nlohmann::ordered_json::parse(R"({"x": 1.0})");
    auto res = expr1.evaluate(data);
    ASSERT_TRUE(res.is_number());
    EXPECT_EQ(static_cast<int>(res.get<double>()), 1);
}

TEST_F(NumberTest, testDouble3) {
    Jsonata expr1("x");
    auto data = nlohmann::ordered_json::parse(R"({"x":1.0})");
    auto res = expr1.evaluate(data);
    ASSERT_TRUE(res.is_number());
    EXPECT_EQ(static_cast<int>(res.get<double>()), 1);
}

TEST_F(NumberTest, testInt) {
    Jsonata expr1("$ / 2");
    auto data = nlohmann::ordered_json::parse("1");
    auto res = expr1.evaluate(data);
    ASSERT_TRUE(res.is_number());
    EXPECT_DOUBLE_EQ(res.get<double>(), 0.5);
}

TEST_F(NumberTest, testConst) {
    Jsonata expr1("1.0");
    auto res = expr1.evaluate(nullptr);
    ASSERT_TRUE(res.is_number());
    EXPECT_EQ(static_cast<int>(res.get<double>()), 1);
}

TEST_F(NumberTest, testLargeNumbersToString) {
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"12345678901234567890", "12345678901234567000"},
        {"-12345678901234567890", "-12345678901234567000"},
        {"9223372036854775807", "9223372036854776000"},
        {"9223372036854775808", "9223372036854776000"},
        {"1.5e19", "15000000000000000000"},
        {"$parseInteger('98765432109876543210', '0')", "98765432109876540000"},
        {"1e15 + 0.5", "1000000000000000"},
        {"1234567890123456.5", "1234567890123460"},
        {"999999999999999", "999999999999999"},
        {"999999999999999.9", "1000000000000000"},
        {"-999999999999999.9", "-1000000000000000"},
        {"12345678901234.5", "12345678901234.5"}};
    for (const auto& [number, expected] : cases) {
        Jsonata expr("$string(" + number + ")");
        EXPECT_EQ(expr.evaluate(nullptr).get<std::string>(), expected) << number;
    }
    Jsonata object("$string({'id': 12345678901234567890})");
    EXPECT_EQ(object.evaluate(nullptr).get<std::string>(),
              "{\"id\":12345678901234567000}");
}

} // namespace jsonata
