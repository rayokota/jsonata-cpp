#include <gtest/gtest.h>
#include <jsonata/Jsonata.h>
#include <nlohmann/json.hpp>
#include <jsonata/JException.h>
#include <vector>
#include <memory>

namespace jsonata {

class NullSafetyTest : public ::testing::Test {
protected:
    void SetUp() override {}
    void TearDown() override {}

    static nlohmann::ordered_json makeArray(const std::vector<nlohmann::ordered_json>& values) {
        nlohmann::ordered_json arr = nlohmann::ordered_json::array();
        for (const auto& v : values) arr.push_back(v);
        return arr;
    }
};

TEST_F(NullSafetyTest, testNullSafety) {
    auto r = Jsonata("$sift(undefined, $uppercase)").evaluate(nullptr);
    EXPECT_TRUE(r.is_null());

    r = Jsonata("$each(undefined, $uppercase)").evaluate(nullptr);
    EXPECT_TRUE(r.is_null());

    r = Jsonata("$keys(null)").evaluate(nullptr);
    EXPECT_TRUE(r.is_null());

    // null is a value, not a missing argument
    const std::vector<std::vector<std::string>> errors = {
        {"$map(null, $uppercase)", "T0410"},
        {"$filter(null, $uppercase)", "T0410"},
        {"$single(null, $uppercase)", "T0410"},
        {"$reduce(null, $uppercase)", "D3050"}};
    for (const auto& c : errors) {
        try {
            Jsonata(c[0]).evaluate(nullptr);
            ADD_FAILURE() << c[0];
        } catch (const JException& e) {
            EXPECT_EQ(e.getError(), c[1]) << c[0];
        }
    }

    r = Jsonata("$lookup(null, 'anykey')").evaluate(nullptr);
    EXPECT_TRUE(r.is_null());

    r = Jsonata("$spread(null)").evaluate(nullptr);
    EXPECT_TRUE(r.is_null());
}

TEST_F(NullSafetyTest, testNullItemsOfInput) {
    const auto input = nlohmann::ordered_json::parse(
        R"({"a":[null,1],"n":[null],"o":{"k":null}})");
    const std::vector<std::vector<std::string>> errors = {
        {"$map(a, $floor)", "T0410"},
        {"$map(a, $sum)", "T0412"},
        {"$filter(a, $floor)", "T0410"},
        {"$single(n, $length)", "T0410"},
        {"$each(o, $uppercase)", "T0410"},
        {"$sift(o, $uppercase)", "T0410"}};
    for (const auto& c : errors) {
        try {
            Jsonata(c[0]).evaluate(input);
            ADD_FAILURE() << c[0];
        } catch (const JException& e) {
            EXPECT_EQ(e.getError(), c[1]) << c[0];
        }
    }
    const std::vector<std::vector<std::string>> results = {
        {"$map(a, function($v) { $v })", "[null,1]"},
        {"$map(a, $type)", R"(["null","number"])"},
        {"function($x)<a<l>:n>{$count($x)}(n)", "1"},
        {"n = [null]", "true"},
        {"$distinct([null, 1, null])", "[null,1]"},
        {"$distinct($append(a, n))", "[null,1]"},
        {"o ~> |$|{'j':1}|", R"({"k":null,"j":1})"},
        {"o ~> |$|{},'k'|", "{}"},
        {"a[0]", "null"},
        {"$exists(a[0])", "true"},
        {"$map(a, function($v) { $exists($v) })", "[true,true]"},
        {"$each(o, $type)", R"("null")"},
        {"$reduce(a, function($x, $y) { $type($x) & $type($y) })", R"("nullnumber")"},
        {"$filter([a, a], function($v) { $v = null })", "[null,null]"}};
    for (const auto& c : results) {
        EXPECT_EQ(Jsonata(c[0]).evaluate(input).dump(), c[1]) << c[0];
    }
}

TEST_F(NullSafetyTest, testFilterNull) {
    auto arrayData = makeArray({1, nullptr});
    Jsonata expr("$filter($, function($v, $i, $a){$v})");
    auto result = expr.evaluate(arrayData);
    ASSERT_TRUE(result.is_number());
    EXPECT_EQ(result.get<int>(), 1);
}

TEST_F(NullSafetyTest, testNotNull) {
    auto result = Jsonata("$not($)").evaluate(nullptr);
    EXPECT_TRUE(result.is_null());
}

TEST_F(NullSafetyTest, testSingleNull) {
    auto arrayData = makeArray({nullptr, 1});
    Jsonata expr("$single($, function($v, $i, $a){ $v })");
    auto result = expr.evaluate(arrayData);
    ASSERT_TRUE(result.is_number());
    EXPECT_EQ(result.get<int>(), 1);
}

TEST_F(NullSafetyTest, testArrayIndexPreservesNull) {
    // Indexing into an array element that is JSON null must yield null,
    // not be filtered out as if it were undefined.
    auto data = nlohmann::ordered_json::parse(
        R"({"data": [[1, null, 3], [2, null, 4], [3, null, 5]]})");
    auto result = Jsonata("[$map(data, function($row) { $row[1] })]").evaluate(data);
    auto expected = nlohmann::ordered_json::parse("[null, null, null]");
    EXPECT_EQ(result, expected);
}

TEST_F(NullSafetyTest, testFilterNullLookup) {
    nlohmann::ordered_json arrayData = nlohmann::ordered_json::array({
        nlohmann::ordered_json::object({{"content", "some"}}),
        nlohmann::ordered_json::object()
    });
    Jsonata expr("$filter($, function($v, $i, $a){$lookup($v, 'content')})");
    auto result = expr.evaluate(arrayData);
    ASSERT_TRUE(result.is_object());
    ASSERT_TRUE(result.contains("content"));
    EXPECT_EQ(result["content"].get<std::string>(), "some");
}

} // namespace jsonata
