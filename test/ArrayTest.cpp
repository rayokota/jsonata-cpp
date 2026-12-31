#include <gtest/gtest.h>
#include <jsonata/Jsonata.h>
#include <nlohmann/json.hpp>
#include <jsonata/JException.h>

namespace jsonata {

class ArrayTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Setup code if needed
    }

    void TearDown() override {
        // Cleanup code if needed
    }
};

TEST_F(ArrayTest, testNegativeIndex) {
    Jsonata expr1("item[-1]");
    auto input1 = nlohmann::ordered_json::parse(R"({"item": []})");
    auto result1 = expr1.evaluate(input1);
    EXPECT_TRUE(result1.is_null());

    Jsonata expr2("$[-1]");
    auto result2 = expr2.evaluate(nlohmann::ordered_json::array());
    EXPECT_TRUE(result2.is_null());
}

TEST_F(ArrayTest, testArray) {
    // Create test data equivalent to Java: Map.of("key", Arrays.asList(Map.of("x", "y"), Map.of("a", "b")))
    auto data = nlohmann::ordered_json::parse(R"({"key": [{"x": "y"}, {"a": "b"}]})");

    // Test first expression: {'key': $append($.[{'x': 'y'}],$.[{'a': 'b'}])}
    Jsonata expr1("{'key': $append($.[{'x': 'y'}],$.[{'a': 'b'}])}");
    auto res1 = expr1.evaluate(data);

    // Test second expression: {'key': $append($.[{'x': 'y'}],[{'a': 'b'}])}
    Jsonata expr2("{'key': $append($.[{'x': 'y'}],[{'a': 'b'}])}");
    auto res2 = expr2.evaluate(data);

    // Compare results - they should be equal
    EXPECT_EQ(res1.dump(), res2.dump());
}

TEST_F(ArrayTest, DISABLED_filterTest) {
    // Frame value not evaluated if used in array filter #45
    // This test is disabled as in the Java version
    Jsonata expr("($arr := [{'x':1}, {'x':2}];$arr[x=$number(variable.field)])");

    auto inputData = nlohmann::ordered_json::parse(R"({"variable": {"field": "1"}})");

    auto result = expr.evaluate(inputData);
    EXPECT_TRUE(result != nullptr);
}

TEST_F(ArrayTest, testIndex) {
    Jsonata expr("($x:=['a','b']; $x#$i.$i)");
    auto result1 = expr.evaluate(nlohmann::ordered_json(1));
    auto expected = nlohmann::ordered_json::parse("[0, 1]");
    EXPECT_EQ(result1.dump(), expected.dump());

    auto result2 = expr.evaluate(nlohmann::ordered_json(nullptr));
    EXPECT_EQ(result2.dump(), expected.dump());
}

TEST_F(ArrayTest, testWildcard) {
    Jsonata expr("*");
    auto input = nlohmann::ordered_json::parse(R"([{"x": 1}])");
    auto result = expr.evaluate(input);
    auto expected = nlohmann::ordered_json::parse(R"({"x": 1})");
    EXPECT_EQ(result.dump(), expected.dump());
}

TEST_F(ArrayTest, testWildcardFilter) {
    auto data = nlohmann::ordered_json::parse(
        R"([{"value": {"Name": "Cell1", "Product": "Product1"}}, {"value": {"Name": "Cell2", "Product": "Product2"}}])");

    Jsonata expression("*[value.Product = 'Product1']");
    auto result1 = expression.evaluate(data);
    auto expected = nlohmann::ordered_json::parse(
        R"({"value": {"Name": "Cell1", "Product": "Product1"}})");
    EXPECT_EQ(result1.dump(), expected.dump());

    Jsonata expression2("**[value.Product = 'Product1']");
    auto result2 = expression2.evaluate(data);
    EXPECT_EQ(result2.dump(), expected.dump());
}

TEST_F(ArrayTest, testAssertCustomMessage) {
    Jsonata expr("$assert(false, 'custom error')");
    try {
        expr.evaluate(nullptr);
        FAIL() << "Expected JException";
    } catch (const JException& e) {
        std::string msg = e.what();
        EXPECT_TRUE(msg.find("custom error") != std::string::npos) << "Expected 'custom error' in: " << msg;
    }
}

TEST_F(ArrayTest, fractionalIndex) {
    // Rounded down, also if negative
    const auto data = nlohmann::ordered_json::parse("[1, 2, 3]");
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"$[0.9]", "1"},      {"$[-0.5]", "3"},
        {"$[-1.5]", "2"},     {"$[[-0.5, -1.5]]", "[2,3]"},
        {"$[1 - 1.5]", "3"}, {"$[-3.5]", "null"},
        {"$[1e300]", "null"}, {"$[0 - 1e300]", "null"}};
    for (const auto& [expression, expected] : cases) {
        EXPECT_EQ(Jsonata(expression).evaluate(data).dump(), expected)
            << expression;
    }
}

TEST_F(ArrayTest, sortKeepsOrderOfEqualItems) {
    const auto data = nlohmann::ordered_json::parse(
        R"([{"k":1,"v":1},{"k":2,"v":1},{"k":3,"v":0},{"k":4,"v":1},{"k":5,"v":0}])");
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"$l.v > $r.v", "[3,5,1,2,4]"},
        {"$l.v < $r.v", "[1,2,4,3,5]"},
        // As in jsonata-js, any number other than 0 swaps the items
        {"$l.v - $r.v", "[3,5,1,2,4]"},
        {"$r.v - $l.v", "[3,5,1,2,4]"},
        {"$l.v > $r.v ? 1 : 0", "[3,5,1,2,4]"},
        {"false", "[1,2,3,4,5]"},
        // Inconsistent, but the result has all the items
        {"true", "[5,4,3,2,1]"},
        // A comparison with a missing value is undefined
        {"$l.x > $r.x", "[1,2,3,4,5]"}};
    for (const auto& [body, expected] : cases) {
        Jsonata expression("$sort($, function($l, $r) { " + body + " }).k");
        EXPECT_EQ(expression.evaluate(data).dump(), expected) << body;
    }
}

TEST_F(ArrayTest, sortMergesInTheOrderOfJsonataJs) {
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"$sort([1,2,1], function($l, $r) { $l != $r })", "[1,1,2]"},
        {"$sort([1,2], function($l, $r) { $l - $r })", "[2,1]"},
        {"$sort([3,1,2,5,4], function($l, $r) { $l - $r })", "[4,5,2,1,3]"},
        {"$sort([1,2], function($l, $r) { [false] })", "[2,1]"},
        {"$sort([1,2], function($l, $r) { /x/ })", "[2,1]"},
        {"$sort([1,2], function($l, $r) { null })", "[1,2]"},
        {"$sort([1,2], function($l, $r) { '' })", "[1,2]"}};
    for (const auto& [text, expected] : cases) {
        EXPECT_EQ(Jsonata(text).evaluate(nullptr).dump(), expected) << text;
    }
}

TEST_F(ArrayTest, sortReportsErrorsOfTheFunction) {
    try {
        Jsonata("$sort([2, 1], function($l, $r) { $error('failed') })")
            .evaluate(nullptr);
        FAIL() << "Expected JException";
    } catch (const JException& e) {
        EXPECT_EQ(e.getError(), "D3137");
    }
}

TEST_F(ArrayTest, rootArray) {
    // $$ is the input itself, also if it is an array
    const std::vector<std::vector<std::string>> cases = {
        {"$$[1]", "[1,2,3]", "2"},
        {"$$[0]", "[1,2,3]", "1"},
        {"$$[-1]", "[1,2,3]", "3"},
        {"$$[3]", "[1,2,3]", "null"},
        {"$$[$ > 1]", "[1,2,3]", "[2,3]"},
        {"$$[[0,2]]", "[1,2,3]", "[1,3]"},
        {"$[$$[1] - 1]", "[1,2,3]", "2"},
        {"$map($, function($v) { $$[1] })", "[1,2]", "[2,2]"},
        {"$sum($$)", "[1,2,3]", "6"},
        {"$$ ~> $sum", "[1,2,3]", "6"},
        {"$ ~> $sum", "[1,2,3]", "6"},
        {"$$ ~> $sum()", "[1,2,3]", "6"},
        {"$$ ~> $join('-')", R"(["a","b"])", R"("a-b")"},
        {"$map($, function($v) { $v ~> $sum })", "[[1,2],[3]]", "[3,3]"},
        {"$$", "[1,2,3]", "[1,2,3]"},
        {"$$[]", "[1]", "[1]"},
        {"$$[0]", "[[1,2],[3]]", "[1,2]"},
        {"$$[0]", "[[1,2]]", "[1,2]"},
        {"$$[a = 1]", R"([{"a":1},{"a":2}])", R"({"a":1})"},
        {"$$[1].a", R"([{"a":1},{"a":2}])", "2"},
        {"$$.a", R"([{"a":1},{"a":2}])", "[1,2]"},
        {"$$[0]", R"({"a":1})", R"({"a":1})"}};
    for (const auto& c : cases) {
        Jsonata expression(c[0]);
        EXPECT_EQ(
            expression.evaluate(nlohmann::ordered_json::parse(c[1])).dump(),
            c[2])
            << c[0] << " " << c[1];
        EXPECT_EQ(expression.evaluate(nlohmann::json::parse(c[1])).dump(), c[2])
            << c[0] << " " << c[1];
    }
}

} // namespace jsonata
