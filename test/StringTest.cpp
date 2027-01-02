#include <gtest/gtest.h>
#include <jsonata/Jsonata.h>
#include <nlohmann/json.hpp>
#include <jsonata/JException.h>
#include <iterator>
#include <sstream>
#include <vector>
#include <memory>
#include <string>
#include <tuple>
#include <utility>

namespace jsonata {

class StringTest : public ::testing::Test {
protected:
    void SetUp() override {}
    void TearDown() override {}

    static nlohmann::ordered_json makeObject(const std::map<std::string, std::string>& data) {
        nlohmann::ordered_json obj = nlohmann::ordered_json::object();
        for (const auto& [k, v] : data) obj[k] = v;
        return obj;
    }
    static nlohmann::ordered_json makeObject(const std::map<std::string, int>& data) {
        nlohmann::ordered_json obj = nlohmann::ordered_json::object();
        for (const auto& [k, v] : data) obj[k] = v;
        return obj;
    }
};

TEST_F(StringTest, stringTest) {
    auto result1 = Jsonata("$string($)").evaluate(nlohmann::ordered_json("abc"));
    ASSERT_TRUE(result1.is_string());
    EXPECT_EQ(result1.get<std::string>(), "abc");

    auto result2 = Jsonata("$string(100.0)").evaluate(nullptr);
    ASSERT_TRUE(result2.is_string());
    EXPECT_EQ(result2.get<std::string>(), "100");
}

TEST_F(StringTest, DISABLED_stringExponentTest) {
    auto data1 = makeObject({{"x", 100}});
    auto result1 = Jsonata("$string(x)").evaluate(data1);
    ASSERT_TRUE(result1.is_string());
    EXPECT_EQ(result1.get<std::string>(), "100");

    auto data2 = nlohmann::ordered_json::parse("{\"x\": 100000000000000000000}");
    auto result2 = Jsonata("$string(x)").evaluate(data2);
    ASSERT_TRUE(result2.is_string());
    EXPECT_EQ(result2.get<std::string>(), "100000000000000000000");

    auto data3 = nlohmann::ordered_json::parse("{\"x\": 1000000000000000000000}");
    auto result3 = Jsonata("$string(x)").evaluate(data3);
    ASSERT_TRUE(result3.is_string());
    EXPECT_EQ(result3.get<std::string>(), "1e+21");
}

TEST_F(StringTest, booleanTest) {
    auto result = Jsonata("$string($)").evaluate(nlohmann::ordered_json(true));
    ASSERT_TRUE(result.is_string());
    EXPECT_EQ(result.get<std::string>(), "true");
}

TEST_F(StringTest, numberTest) {
    auto result = Jsonata("$string(5)").evaluate(nullptr);
    ASSERT_TRUE(result.is_string());
    EXPECT_EQ(result.get<std::string>(), "5");
}

TEST_F(StringTest, arrayTest) {
    auto result = Jsonata("[1..5].$string()").evaluate(nullptr);
    ASSERT_TRUE(result.is_array());
    std::vector<std::string> expected = {"1", "2", "3", "4", "5"};
    ASSERT_EQ(result.size(), expected.size());
    for (size_t i = 0; i < expected.size(); ++i) {
        ASSERT_TRUE(result[i].is_string());
        EXPECT_EQ(result[i].get<std::string>(), expected[i]);
    }
}

TEST_F(StringTest, mapTest) {
    nlohmann::ordered_json emptyMap = nlohmann::ordered_json::object();
    auto result = Jsonata("$string($)").evaluate(emptyMap);
    ASSERT_TRUE(result.is_string());
    EXPECT_EQ(result.get<std::string>(), "{}");
}

TEST_F(StringTest, map2Test) {
    auto data = makeObject({{"x", 1}});
    auto result = Jsonata("$string($)").evaluate(data);
    ASSERT_TRUE(result.is_string());
    EXPECT_EQ(result.get<std::string>(), "{\"x\":1}");
}

TEST_F(StringTest, escapeTest) {
    auto result1 = Jsonata("$string($)").evaluate(makeObject({{"a", std::string("\"")}}));
    ASSERT_TRUE(result1.is_string());
    // The result contains an escaped quote in JSON string
    EXPECT_EQ(result1.get<std::string>(), "{\"a\":\"\\\"\"}");

    auto result2 = Jsonata("$string($)").evaluate(makeObject({{"a", std::string("\\")}}));
    ASSERT_TRUE(result2.is_string());
    EXPECT_EQ(result2.get<std::string>(), "{\"a\":\"\\\\\"}");

    auto result3 = Jsonata("$string($)").evaluate(makeObject({{"a", std::string("\t")}}));
    ASSERT_TRUE(result3.is_string());
    EXPECT_EQ(result3.get<std::string>(), "{\"a\":\"\\t\"}");

    auto result4 = Jsonata("$string($)").evaluate(makeObject({{"a", std::string("\n")}}));
    ASSERT_TRUE(result4.is_string());
    EXPECT_EQ(result4.get<std::string>(), "{\"a\":\"\\n\"}");

    auto result5 = Jsonata("$string($)").evaluate(makeObject({{"a", "</"}}));
    ASSERT_TRUE(result5.is_string());
    EXPECT_EQ(result5.get<std::string>(), "{\"a\":\"</\"}");
}

TEST_F(StringTest, splitTest) {
    nlohmann::ordered_json emptyMap = nlohmann::ordered_json::object();
    auto result1 = Jsonata("$split(a, '-')").evaluate(emptyMap);
    EXPECT_TRUE(result1.is_null());

    auto result2 = Jsonata("a ~> $split('-')").evaluate(emptyMap);
    EXPECT_TRUE(result2.is_null());

    auto result3 = Jsonata("$split('', '')").evaluate(nullptr);
    ASSERT_TRUE(result3.is_array());
    EXPECT_EQ(result3.size(), 0);

    auto result4 = Jsonata("$split('a1b2c3d4', '', 4)").evaluate(nullptr);
    ASSERT_TRUE(result4.is_array());
    std::vector<std::string> expected = {"a", "1", "b", "2"};
    ASSERT_EQ(result4.size(), expected.size());
    for (size_t i = 0; i < expected.size(); ++i) {
        ASSERT_TRUE(result4[i].is_string());
        EXPECT_EQ(result4[i].get<std::string>(), expected[i]);
    }

    auto result5 = Jsonata("$split('this..is.a.test', '.')").evaluate(nullptr);
    ASSERT_TRUE(result5.is_array());
    std::vector<std::string> expected5 = {"this", "", "is", "a", "test"};
    ASSERT_EQ(result5.size(), expected5.size());
    for (size_t i = 0; i < expected5.size(); ++i) {
        ASSERT_TRUE(result5[i].is_string());
        EXPECT_EQ(result5[i].get<std::string>(), expected5[i]);
    }

    auto result6 = Jsonata("$split('this..is.a.test...', '.')").evaluate(nullptr);
    ASSERT_TRUE(result6.is_array());
    std::vector<std::string> expected6 = {"this", "", "is", "a", "test", "", "", ""};
    ASSERT_EQ(result6.size(), expected6.size());
    for (size_t i = 0; i < expected6.size(); ++i) {
        ASSERT_TRUE(result6[i].is_string());
        EXPECT_EQ(result6[i].get<std::string>(), expected6[i]);
    }
}

TEST_F(StringTest, trimTest) {
    auto result1 = Jsonata("$trim(\"\n\")").evaluate(nullptr);
    ASSERT_TRUE(result1.is_string());
    EXPECT_EQ(result1.get<std::string>(), "");

    auto result2 = Jsonata("$trim(\" \")").evaluate(nullptr);
    ASSERT_TRUE(result2.is_string());
    EXPECT_EQ(result2.get<std::string>(), "");

    auto result3 = Jsonata("$trim(\"\")").evaluate(nullptr);
    ASSERT_TRUE(result3.is_string());
    EXPECT_EQ(result3.get<std::string>(), "");

    auto result4 = Jsonata("$trim(notthere)").evaluate(nullptr);
    EXPECT_TRUE(result4.is_null());
}

TEST_F(StringTest, evalTest) {
    auto result = Jsonata("(\n  $data := {'Wert1': 'AAA', 'Wert2': 'BBB'};\n  $eval('$data.Wert1')\n)").evaluate(nullptr);
    ASSERT_TRUE(result.is_string());
    EXPECT_EQ(result.get<std::string>(), "AAA");
}

TEST_F(StringTest, evalSeesEnclosingVariableBindingTest) {
    // $eval's dynamically-parsed expression must see variables bound in
    // the enclosing scope (here, via an in-expression := assignment), not
    // just a static top-level environment (regression test).
    Jsonata expr("($x := 5; $eval(\"$x + 1\"))");
    auto result = expr.evaluate(nullptr);
    ASSERT_TRUE(result.is_number());
    EXPECT_EQ(result.get<int64_t>(), 6);
}

TEST_F(StringTest, evalSeesExplicitTopLevelBindingsTest) {
    // Same as above, but for bindings passed via evaluate()'s bindings
    // argument rather than an in-expression assignment.
    Jsonata expr("$eval(\"$x\")");
    auto bindingFrame = expr.createFrame();
    bindingFrame->bind("x", int64_t(42));
    auto result = expr.evaluate(nullptr, bindingFrame);
    ASSERT_TRUE(result.is_number());
    EXPECT_EQ(result.get<int64_t>(), 42);
}

TEST_F(StringTest, evalUnaffectedBySiblingArgumentScopeTest) {
    // $eval's second (focus) argument is evaluated before its own body
    // runs, and here contains a nested block with its own environment.
    // Confirms evaluating that sibling argument doesn't leave the tracked
    // "current" environment pointing at the inner block's scope, which
    // would otherwise cause $eval to resolve $x (from the outer scope) as
    // undefined instead of 5. (jsonata-python had this bug; jsonata-cpp
    // does not, verified as a regression test.)
    Jsonata expr("($x := 5; $eval(\"$x\", (($y := 1; $y))))");
    auto result = expr.evaluate(nullptr);
    ASSERT_TRUE(result.is_number());
    EXPECT_EQ(result.get<int64_t>(), 5);
}

TEST_F(StringTest, stackGuardrailStopsNonTailRecursionTest) {
    // Ackermann is not tail-recursive, so its eval-apply depth grows with
    // each call. A small `stack` bound should trip before it completes.
    std::string ackExpr =
        "($ack := function($m, $n) { $m = 0 ? $n + 1 : ($n = 0 ? "
        "$ack($m - 1, 1) : $ack($m - 1, $ack($m, $n - 1))) }; $ack(4, 3))";
    Jsonata expr(ackExpr, defaultRegexEngine(), std::nullopt, 50);
    try {
        expr.evaluate(nullptr);
        FAIL() << "Expected JException D1011";
    } catch (const JException& e) {
        EXPECT_EQ(e.getError(), "D1011");
    }
}

TEST_F(StringTest, stackGuardrailAllowsBoundedRecursionTest) {
    // A stack bound that's high enough for the actual recursion depth
    // should not interfere with a normal, terminating evaluation.
    std::string ackExpr =
        "($ack := function($m, $n) { $m = 0 ? $n + 1 : ($n = 0 ? "
        "$ack($m - 1, 1) : $ack($m - 1, $ack($m, $n - 1))) }; $ack(3, 4))";
    Jsonata expr(ackExpr, defaultRegexEngine(), std::nullopt, 1000);
    auto result = expr.evaluate(nullptr);
    ASSERT_TRUE(result.is_number());
    EXPECT_EQ(result.get<int64_t>(), 125);
}

TEST_F(StringTest, timeoutGuardrailStopsInfiniteTailRecursionTest) {
    // Tail recursion doesn't grow the eval-apply depth, so only the
    // `timeout` guardrail (not `stack`) can catch this infinite loop.
    Jsonata expr("($f := function($n) { $f($n + 1) }; $f(0))",
                defaultRegexEngine(), 100, std::nullopt);
    try {
        expr.evaluate(nullptr);
        FAIL() << "Expected JException D1012";
    } catch (const JException& e) {
        EXPECT_EQ(e.getError(), "D1012");
    }
}

TEST_F(StringTest, stackGuardrailPropagatesThroughEvalTest) {
    // $eval() reuses the enclosing instance's environment directly, so a
    // `stack` bound configured on the outer expression must also apply to
    // dynamically-evaluated code (regression test for guardrail bypass).
    std::string ackExpr =
        "($ack := function($m, $n) { $m = 0 ? $n + 1 : ($n = 0 ? "
        "$ack($m - 1, 1) : $ack($m - 1, $ack($m, $n - 1))) }; "
        "$ack(4, 3))";
    Jsonata expr("$eval(\"" + ackExpr + "\")", defaultRegexEngine(),
                std::nullopt, 50);
    // Unlike jsonata-java (which wraps every $eval-time error, guardrail or
    // not, into a generic D3121), jsonata-cpp's functionEval re-throws
    // JException as-is, so the original D1011 code survives here.
    try {
        expr.evaluate(nullptr);
        FAIL() << "Expected JException D1011";
    } catch (const JException& e) {
        EXPECT_EQ(e.getError(), "D1011");
    }
}

// Evaluates the expression with the given `sequence` bound and returns the
// error code it raised, or an empty string if it didn't raise one
static std::string sequenceGuardrailError(
    const std::string& expression, int64_t sequence,
    const nlohmann::ordered_json& input = nullptr) {
    Jsonata expr(expression, defaultRegexEngine(), std::nullopt, std::nullopt,
                 sequence);
    try {
        expr.evaluate(input);
    } catch (const JException& e) {
        return e.getError();
    }
    return "";
}

TEST_F(StringTest, sequenceGuardrailStopsLargeRangesTest) {
    EXPECT_EQ(sequenceGuardrailError("[0..1001]", 1000), "D2015");
}

TEST_F(StringTest, sequenceGuardrailStopsLargeIntermediateSequencesTest) {
    EXPECT_EQ(sequenceGuardrailError("[0..100].([0..100]) ~> $count()", 1000),
              "D2015");
}

TEST_F(StringTest, sequenceGuardrailStopsAppendingLargeSequencesTest) {
    EXPECT_EQ(
        sequenceGuardrailError("$append([0..600], [0..600]) ~> $count()", 1000),
        "D2015");
}

TEST_F(StringTest, sequenceGuardrailStopsLargeWildcardResultsTest) {
    // $append's result keeps the bound, so the wildcard's accumulator stays
    // bounded after appending an array value
    auto input = nlohmann::ordered_json::parse(R"({"a": [1, 2], "b": 3})");
    EXPECT_EQ(sequenceGuardrailError("* ~> $count()", 2, input), "D2015");
}

TEST_F(StringTest, sequenceGuardrailStopsLargeDescendantResultsTest) {
    auto input = nlohmann::ordered_json::parse(R"({"a": 1, "b": 2})");
    EXPECT_EQ(sequenceGuardrailError("** ~> $count()", 2, input), "D2015");
}

TEST_F(StringTest, sequenceGuardrailStopsLargeTupleStreamsTest) {
    // The tuples are discarded by the filter, but are still bounded while
    // they're built
    nlohmann::ordered_json input = {{"a", nlohmann::ordered_json::array()},
                                    {"b", nlohmann::ordered_json::array()}};
    for (int i = 0; i <= 100; ++i) {
        input["a"].push_back(i);
        input["b"].push_back(i);
    }
    EXPECT_EQ(sequenceGuardrailError("a@$x.b@$y[false]", 1000, input),
              "D2015");
}

TEST_F(StringTest, sequenceGuardrailAllowsExactLimitRangeTest) {
    Jsonata expr("[0..2]", defaultRegexEngine(), std::nullopt, std::nullopt, 3);
    EXPECT_EQ(expr.evaluate(nullptr), nlohmann::ordered_json({0, 1, 2}));
}

TEST_F(StringTest, sequenceGuardrailAppliesToFunctionsAppliedOutsideEvaluationTest) {
    // A function obtained from a parsed expression and applied afterwards,
    // outside any evaluation, still has the expression's max sequence length
    Jsonata evaluator(defaultRegexEngine(), std::nullopt, std::nullopt, 3);
    auto env = evaluator.getEnvironment();
    auto fn = evaluator.evaluate(evaluator.parse("function() { [1..4] }"),
                                 std::any{}, env);
    try {
        evaluator.apply(fn, Utils::JList{}, std::any{}, env);
        FAIL() << "Expected JException D2015";
    } catch (const JException& e) {
        EXPECT_EQ(e.getError(), "D2015");
    }
}

TEST_F(StringTest, sequenceGuardrailAppliesToParsedExpressionsTest) {
    Jsonata evaluator(defaultRegexEngine(), std::nullopt, std::nullopt, 2);
    auto ast = evaluator.parse("[0..3]");
    try {
        evaluator.evaluate(ast, std::any{}, evaluator.getEnvironment());
        FAIL() << "Expected JException D2015";
    } catch (const JException& e) {
        EXPECT_EQ(e.getError(), "D2015");
    }
}

TEST_F(StringTest, sequenceGuardrailInsertsFromSinglePassIteratorsTest) {
    // Checking the bound mustn't consume the items of a single-pass iterator
    auto insertInts = [](const std::string& ints, int64_t sequence) {
        auto previous = Utils::setMaxSequenceLength(sequence);
        auto list = Utils::createSequence();
        Utils::setMaxSequenceLength(previous);
        std::istringstream stream(ints);
        list.insert(list.end(), std::istream_iterator<int>(stream),
                    std::istream_iterator<int>());
        return list.size();
    };
    EXPECT_EQ(insertInts("1 2 3", 3), 3u);
    try {
        insertInts("1 2 3", 2);
        FAIL() << "Expected JException D2015";
    } catch (const JException& e) {
        EXPECT_EQ(e.getError(), "D2015");
    }
}

TEST_F(StringTest, sequenceGuardrailAllowsSequencesWithinLimitTest) {
    Jsonata expr1("[0..30].([0..30]) ~> $count()", defaultRegexEngine(),
                  std::nullopt, std::nullopt, 1000);
    EXPECT_EQ(expr1.evaluate(nullptr), 961);
    Jsonata expr2("$append([0..499], [0..499]) ~> $count()",
                  defaultRegexEngine(), std::nullopt, std::nullopt, 1000);
    EXPECT_EQ(expr2.evaluate(nullptr), 1000);
}

TEST_F(StringTest, sequenceGuardrailPropagatesThroughEvalTest) {
    // As with `stack`, jsonata-cpp's functionEval re-throws JException as-is,
    // so the original D2015 code survives here.
    EXPECT_EQ(
        sequenceGuardrailError("$eval('[0..100].([0..100]) ~> $count()')", 1000),
        "D2015");
}

TEST_F(StringTest, sequenceGuardrailIsRestoredAfterEvaluateTest) {
    // The bound only applies to the evaluation of the expression it was
    // configured on, not to later evaluations on the same thread.
    EXPECT_EQ(sequenceGuardrailError("[0..100].([0..100]) ~> $count()", 1000),
              "D2015");
    Jsonata unlimited("[0..100].([0..100]) ~> $count()");
    EXPECT_EQ(unlimited.evaluate(nullptr), 10201);
}

TEST_F(StringTest, regexTest) {
    auto input = makeObject({{"foo", 1}, {"bar", 2}});
    auto result = Jsonata("($matcher := $eval('/^' & 'foo' & '/i'); $.$spread()[$.$keys() ~> $matcher])").evaluate(input);
    ASSERT_TRUE(result.is_object());
    auto expected = makeObject({{"foo", 1}});
    EXPECT_EQ(result, expected);
}

TEST_F(StringTest, fieldnameWithSpecialCharTest) {
    Jsonata expr("$ ~> |$|{}|");
    nlohmann::ordered_json input;
    input["a\nb"] = "c\nd";
    auto result = expr.evaluate(input);
    EXPECT_EQ(result, input);
}

TEST_F(StringTest, regexLiteralTest) {
    // Verify regex at end of expression doesn't crash (issue #88)
    EXPECT_NO_THROW({
        Jsonata expr("/^test.*$/");
        expr.evaluate(nullptr);
    });
}

TEST_F(StringTest, evalRegexTest) {
    // Verify $eval of regex at end of expression doesn't crash (issue #88)
    EXPECT_NO_THROW({
        Jsonata expr("$eval('/^test.*$/')");
        expr.evaluate(nullptr);
    });
}

TEST_F(StringTest, evalRegexCheckAnswerDataTest) {
    Jsonata expr("(\n    $matcher := $eval('/l/');\n    ('Hello World' ~> $matcher);\n)");
    auto result = expr.evaluate(nullptr);
    ASSERT_TRUE(result.is_object());
    EXPECT_EQ(result["match"].get<std::string>(), "l");
    EXPECT_EQ(result["start"].get<long long>(), 2);
    EXPECT_EQ(result["end"].get<long long>(), 3);
    ASSERT_TRUE(result["groups"].is_array());
    EXPECT_TRUE(result["groups"].empty());
}

TEST_F(StringTest, evalRegexCallNextTest) {
    Jsonata expr("(\n    $matcher := $eval('/l/');\n    ('Hello World' ~> $matcher).next();\n)");
    auto result = expr.evaluate(nullptr);
    ASSERT_TRUE(result.is_object());
    EXPECT_EQ(result["match"].get<std::string>(), "l");
    EXPECT_EQ(result["start"].get<long long>(), 3);
    EXPECT_EQ(result["end"].get<long long>(), 4);
    ASSERT_TRUE(result["groups"].is_array());
    EXPECT_TRUE(result["groups"].empty());
}

TEST_F(StringTest, DISABLED_replaceTest) {
    auto input = nlohmann::ordered_json("http://example.org/test{par}");
    auto result = Jsonata("$replace($, /{par}/, '')").evaluate(input);
    ASSERT_TRUE(result.is_string());
    EXPECT_EQ(result.get<std::string>(), "http://example.org/test");
}

static nlohmann::ordered_json evalExpr(const std::string& expression) {
    return Jsonata(expression).evaluate(nullptr);
}

static std::vector<int64_t> matchIndexes(const std::string& expression) {
    std::vector<int64_t> indexes;
    for (const auto& m : evalExpr(expression)) {
        indexes.push_back(m["index"].get<int64_t>());
    }
    return indexes;
}

TEST_F(StringTest, matchLimit) {
    EXPECT_EQ(matchIndexes("$match('ababab', /ab/)"),
              (std::vector<int64_t>{0, 2, 4}));
    EXPECT_TRUE(evalExpr("$match('ababab', /ab/, 0)").is_null());
    EXPECT_EQ(evalExpr("$match('ababab', /ab/, 1)"),
              nlohmann::ordered_json::parse(
                  R"({"match": "ab", "index": 0, "groups": []})"));
    EXPECT_EQ(matchIndexes("$match('ababab', /ab/, 2)"),
              (std::vector<int64_t>{0, 2}));
    EXPECT_EQ(matchIndexes("$match('ababab', /ab/, 5)"),
              (std::vector<int64_t>{0, 2, 4}));
}

// With a limit of 0 the result is known in advance, so the input isn't
// scanned for matches
TEST_F(StringTest, matchZeroLimitSkipsMatcher) {
    class CountingRegex : public IRegex {
       public:
        CountingRegex(std::shared_ptr<IRegex> regex, int& findAllCalls)
            : regex_(std::move(regex)), findAllCalls_(findAllCalls) {}
        bool test(const std::string& str) const override {
            return regex_->test(str);
        }
        std::optional<RegexMatch> findFirst(const std::string& str,
                                            size_t start) const override {
            return regex_->findFirst(str, start);
        }
        std::vector<RegexMatch> findAll(const std::string& str) const override {
            findAllCalls_++;
            return regex_->findAll(str);
        }
        std::vector<std::string> split(const std::string& str) const override {
            return regex_->split(str);
        }

       private:
        std::shared_ptr<IRegex> regex_;
        int& findAllCalls_;
    };

    int findAllCalls = 0;
    RegexEngine engine = [&findAllCalls](const std::string& pattern,
                                         const RegexFlags& flags) {
        return std::make_shared<CountingRegex>(
            defaultRegexEngine()(pattern, flags), findAllCalls);
    };
    EXPECT_TRUE(Jsonata("$match('ababab', /ab/, 0)", engine)
                    .evaluate(nullptr)
                    .is_null());
    EXPECT_EQ(findAllCalls, 0);
    EXPECT_EQ(Jsonata("$match('ababab', /ab/, 1)", engine)
                  .evaluate(nullptr)["index"],
              0);
    EXPECT_EQ(findAllCalls, 1);
}

TEST_F(StringTest, matchFractionalLimit) {
    EXPECT_EQ(matchIndexes("$match('ababab', /ab/, 4/2)"),
              (std::vector<int64_t>{0, 2}));
    // Like jsonata-js, matches are returned while the count is less than the
    // limit
    EXPECT_EQ(matchIndexes("$match('ababab', /ab/, 1.5)"),
              (std::vector<int64_t>{0, 2}));
}

TEST_F(StringTest, matchLargeLimit) {
    // INT64_MAX rounds up to 2^63 as a double, which doesn't fit in int64_t
    auto input = nlohmann::ordered_json::parse(
        R"({"limit": 9223372036854775807})");
    auto result = Jsonata("$match('ababab', /ab/, limit)").evaluate(input);
    ASSERT_EQ(result.size(), 3u);
    EXPECT_EQ(Jsonata("$match('ababab', /ab/, 1e300)").evaluate(nullptr).size(),
              3u);
}

TEST_F(StringTest, matchNegativeLimit) {
    try {
        evalExpr("$match('ababab', /ab/, -1)");
        FAIL() << "Expected JException";
    } catch (const JException& ex) {
        EXPECT_EQ(ex.getError(), "D3040");
    }
}

TEST_F(StringTest, partialApplicationWithMap) {
    // Only ? placeholders are unbound, so $map doesn't pass the index as a
    // trailing argument
    EXPECT_EQ(evalExpr("$map(['abc', 'abc', 'abc'], $substring(?, 1))"),
              nlohmann::ordered_json::parse(R"(["bc", "bc", "bc"])"));
    EXPECT_EQ(evalExpr("$map(['ab', 'ab'], $match(?, /ab/)).match"),
              nlohmann::ordered_json::parse(R"(["ab", "ab"])"));
    EXPECT_EQ(evalExpr("$map(['ababab', 'ababab'], $match(?, /ab/)).index"),
              nlohmann::ordered_json::parse(R"([0, 2, 4, 0, 2, 4])"));
}

TEST_F(StringTest, partialApplicationOfLambda) {
    // An argument that isn't supplied is bound to undefined, not left as a
    // parameter that $map would pass the index into
    EXPECT_EQ(evalExpr("($f := function($a, $b){ [$a, $b] }; "
                       "$map([1, 2], $f(?)))"),
              nlohmann::ordered_json::parse(R"([[1], [2]])"));
}

TEST_F(StringTest, partialApplicationOfSignedLambda) {
    // Like jsonata-js, the partial is not validated against the lambda's
    // signature, which describes all of its parameters
    EXPECT_EQ(evalExpr("($f := function($a, $b)<nn:n>{ $a }; "
                       "$map([1, 2], $f(?)))"),
              nlohmann::ordered_json::parse("[1, 2]"));
    EXPECT_EQ(evalExpr("($f := function($a, $b)<nn:n>{ $a + $b }; "
                       "$f(?, 2)(3))"),
              nlohmann::ordered_json(5));
    try {
        evalExpr("($f := function($a, $b)<nn:n>{ $a + $b }; $f(?, 2)('a'))");
        FAIL() << "Expected JException";
    } catch (const JException& ex) {
        EXPECT_EQ(ex.getError(), "T2001");
    }
}

TEST_F(StringTest, partialApplicationOptionalArgs) {
    // Trailing args that weren't supplied aren't passed to the native function
    EXPECT_EQ(evalExpr("$sort(?)([3, 1, 2])"),
              nlohmann::ordered_json::parse(R"([1, 2, 3])"));
    EXPECT_EQ(evalExpr("$map([[3, 1, 2], [2, 1]], $sort(?))"),
              nlohmann::ordered_json::parse(R"([[1, 2, 3], [1, 2]])"));
}

TEST_F(StringTest, undefinedArgs) {
    EXPECT_EQ(evalExpr("$substring('abc', $nothing)"), "abc");
    EXPECT_EQ(evalExpr("$substring('abc', $nothing, 1)"), "");
    EXPECT_EQ(evalExpr("$substring(?, $nothing)('abc')"), "abc");
    EXPECT_EQ(evalExpr("$substringBefore('abc', $nothing)"), "abc");
    EXPECT_EQ(evalExpr("$substringAfter('abc', $nothing)"), "abc");
    EXPECT_EQ(evalExpr("$pad('abc', $nothing)"), "abc");
    EXPECT_TRUE(evalExpr("$contains('abc', $nothing)").is_null());
    EXPECT_TRUE(evalExpr("$split('abc', $nothing)").is_null());
    EXPECT_TRUE(evalExpr("$split('abc', $nothing, 1)").is_null());
    EXPECT_TRUE(evalExpr("$replace('abc', $nothing, 'x')").is_null());
    EXPECT_TRUE(evalExpr("'abc' ~> $replace($nothing, 'x')").is_null());
    EXPECT_TRUE(evalExpr("'abc' ~> $split($nothing)").is_null());
}

TEST_F(StringTest, padLongPadding) {
    std::string chars;
    for (int i = 0; i < 50000; i++) {
        chars += "ab";
    }
    const nlohmann::ordered_json input = {{"c", chars}};
    EXPECT_EQ(Jsonata("$pad('', 100000, c)").evaluate(input), chars);
    EXPECT_EQ(Jsonata("$pad('', -100000, c)").evaluate(input), chars);
    EXPECT_EQ(Jsonata("$pad('x', 5, c)").evaluate(input), "xabab");
    EXPECT_EQ(evalExpr("$pad('x', 6, 'abc')"), "xabcab");
    EXPECT_EQ(evalExpr("$pad('x', -7, 'abc')"), "abcabcx");
    EXPECT_EQ(evalExpr("$pad('x', 3, '')"), "x  ");
    EXPECT_EQ(evalExpr("$pad('x', 4, '\xF0\x9F\x98\x82' & 'b')"),
              "x\xF0\x9F\x98\x82" "b\xF0\x9F\x98\x82");
}

TEST_F(StringTest, nullArgs) {
    for (const char* expression :
         {"$substring('abc', null)", "$substring('abc', 1, null)",
          "$substring('abc', $nothing, null)", "$substring($nothing, null)",
          "$substring($nothing, 1, null)", "$pad('abc', null)",
          "$pad('abc', 5, null)", "$pad($nothing, null)",
          "$substringBefore('abc', null)", "$substringBefore($nothing, null)",
          "$substringAfter('abc', null)", "$substringAfter($nothing, null)",
          "$contains('abc', null)", "$contains($nothing, null)",
          "$split('abc', null)", "$split($nothing, null)",
          "$replace('abc', null, 'x')", "$replace($nothing, null, 'x')"}) {
        try {
            evalExpr(expression);
            ADD_FAILURE() << "Expected JException for " << expression;
        } catch (const JException& ex) {
            EXPECT_EQ(ex.getError(), "T0410") << expression;
        }
    }
}

TEST_F(StringTest, nullArgMessage) {
    try {
        evalExpr("$substring('abc', 1, null)");
        FAIL() << "Expected JException";
    } catch (const JException& ex) {
        EXPECT_STREQ(ex.what(),
                     "Argument 3 of Object substring does not match Object "
                     "signature");
    }
}

TEST_F(StringTest, replaceWithAnchor) {
    EXPECT_EQ(evalExpr("$replace('aab', /^a/, 'x')"), "xab");
    EXPECT_EQ(evalExpr("$replace('aab', /^a|b/, 'x')"), "xax");
    EXPECT_EQ(evalExpr("$replace('aab', /[^b]/, 'x')"), "xxb");
    EXPECT_EQ(evalExpr("$replace('aab', /\\ba/, 'x')"), "xab");
    // ^ doesn't match again, and \b still sees the character before
    EXPECT_EQ(evalExpr("$replace('aab', /^a|\\ba/, 'x')"), "xab");
    EXPECT_EQ(evalExpr("$replace('aab', /^a|\\Ba/, 'x')"), "xxb");
    EXPECT_EQ(evalExpr("$replace('aab', /^a|\\ba/, 'x', 5)"), "xab");
    EXPECT_EQ(evalExpr("$replace('a^a', /^a|\\^/, 'x')"), "xxa");
    EXPECT_EQ(evalExpr("$replace('aab', /(^a)|(b)/, '[$1$2]')"), "[a]a[b]");
    // the ^ is a character of the class
    EXPECT_EQ(evalExpr("$replace('^a^', /[[:alpha:]^]/, 'x')"), "xxx");
}

TEST_F(StringTest, replaceWithLimit) {
    // The replaced text is not searched again
    EXPECT_EQ(evalExpr("$replace('abc', /[a-c]/, 'x$0', 2)"), "xaxbc");
    EXPECT_EQ(evalExpr("$replace('bbbb', /b/, 'xb', 2)"), "xbxbbb");
    EXPECT_EQ(evalExpr("$replace('bbbb', 'b', 'xb', 2)"), "xbxbbb");
    EXPECT_EQ(evalExpr("$replace('bbbb', /b/, 'x', 1.5)"), "xxbb");
    EXPECT_EQ(evalExpr("$replace('bbbb', 'b', 'x', 0)"), "bbbb");
    EXPECT_EQ(evalExpr("$replace('bbbb', 'b', 'x', 9)"), "xxxx");
    EXPECT_EQ(evalExpr("$replace('aab', /^a/, 'x', 2)"), "xab");
    // A string is not a regular expression, and has no groups
    EXPECT_EQ(evalExpr("$replace('a.b.c', '.', '$0', 1)"), "a$0b.c");
    EXPECT_EQ(evalExpr("$replace('hello', /l/, function($m) { "
                       "$uppercase($m.match) }, 1)"),
              "heLlo");
    EXPECT_EQ(evalExpr("$replace('hello', /l/, function($m) { 1 }, 0)"),
              "hello");
    for (const char* limit : {"-1", "-0.5", "-2"}) {
        try {
            evalExpr("$replace('abc', 'b', 'x', " + std::string(limit) + ")");
            ADD_FAILURE() << "Expected JException for " << limit;
        } catch (const JException& ex) {
            EXPECT_EQ(ex.getError(), "D3011") << limit;
        }
    }
}

TEST_F(StringTest, splitKeepsEmptyStrings) {
    const auto split = [](const std::string& args) {
        return evalExpr("$split(" + args + ")").dump();
    };
    EXPECT_EQ(split("'b1b', /b/"), R"(["","1",""])");
    EXPECT_EQ(split("'b1b', /(b)/"), R"(["","1",""])");
    EXPECT_EQ(split("'abb', /b/"), R"(["a","",""])");
    EXPECT_EQ(split("'b', /b/"), R"(["",""])");
    EXPECT_EQ(split("'abb', /b/, 2"), R"(["a",""])");
    EXPECT_EQ(split("'a1b2c', /[0-9]/, 1.5"), R"(["a","b"])");
    EXPECT_EQ(split("'a,b,c', ',', 1.5"), R"(["a"])");
    EXPECT_EQ(split("'abc', /x/"), R"(["abc"])");
    EXPECT_EQ(split("'a, b;c', /\\s*(,|;)\\s*/"), R"(["a","b","c"])");
}

TEST_F(StringTest, regexCalledAsFunctionReturnsGroups) {
    EXPECT_EQ(evalExpr("('xabcd' ~> /(a)(b)|(c)(d)/).groups").dump(),
              R"(["a","b",null,null])");
    EXPECT_EQ(evalExpr("('xabcd' ~> /(a)(b)|(c)(d)/).next().groups").dump(),
              R"([null,null,"c","d"])");
    // A group that didn't match is undefined, not null
    EXPECT_EQ(evalExpr("$map(('b' ~> /(a)?(b)/).groups, $uppercase)"), "B");
    EXPECT_EQ(evalExpr("$map(('b' ~> /(a)?(b)/).groups, $exists)").dump(), "[false,true]");
    EXPECT_EQ(evalExpr("$exists(('b' ~> /(a)?(b)/).groups[0])"), false);
    EXPECT_EQ(evalExpr("('hello' ~> /l/).groups").dump(), "[]");
    EXPECT_EQ(evalExpr("('hello' ~> /l/).match"), "l");
}

TEST_F(StringTest, numberFromString) {
    const std::vector<std::pair<std::string, double>> valid = {
        {"12.50", 12.5}, {"-1e2", -100}, {"007", 7},   {"1E+3", 1000},
        {"0x1f", 31},    {"0X1F", 31},   {"0o17", 15}, {"0O17", 15},
        {"0b11", 3},     {"0B11", 3},    {"1e-400", 0},
        {"0xFFFFFFFFFFFFFFFFFF", 4722366482869645213696.0},
        // rounded once
        {"0x200000000000011", 144115188075855904.0},
        {"0b1000000000000000000000000000000000000000000000000000010001",
         144115188075855904.0},
        {"0x20000000000001", 9007199254740992.0},
        {"0x20000000000003", 9007199254740996.0},
        {"0x100000000000008000000001", 4951760157141522199108124672.0}};
    for (const auto& [text, expected] : valid) {
        EXPECT_EQ(Jsonata("$number($)").evaluate(nlohmann::ordered_json(text)).get<double>(), expected)
            << text;
    }
    for (const std::string text :
         {"", "abc", " 1", "1 ", "1.", ".5", "+5", "1_000", "nan", "inf",
          "Infinity", "1e999", "1e", "-", "0x", "0xg", "0o8", "0b2", "0b1_1",
          "-0x1", "0x-1", "0x1p3", "5\n"}) {
        try {
            Jsonata("$number($)").evaluate(nlohmann::ordered_json(text));
            ADD_FAILURE() << "Expected JException for " << text;
        } catch (const JException& ex) {
            EXPECT_EQ(ex.getError(), "D3030") << text;
        }
    }
}

TEST_F(StringTest, nonAsciiInArraysAndObjects) {
    EXPECT_EQ(Jsonata("$string($)").evaluate(nlohmann::ordered_json::parse(
                  R"({"größe": ["é", "日本", "😀", "a\n"]})")),
              "{\"größe\":[\"é\",\"日本\",\"😀\",\"a\\n\"]}");
    EXPECT_EQ(evalExpr("$string(['é'], true)"), "[\n  \"é\"\n]");
    EXPECT_EQ(evalExpr("'Customer: ' & {'name': 'Zoë'}"), "Customer: {\"name\":\"Zoë\"}");
    // Escaping a control character doesn't change the numbers after it
    EXPECT_EQ(evalExpr(R"($string(['\u0001\u001f', 10, 255]))"), R"(["\u0001\u001f",10,255])");
}

TEST_F(StringTest, decodeUrl) {
    auto decode = [](const std::string& function, const std::string& url) {
        return Jsonata(function + "($)").evaluate(nlohmann::ordered_json(url)).get<std::string>();
    };
    // Escapes of the characters that have a meaning in a URL are kept
    EXPECT_EQ(decode("$decodeUrl", "https://example.com/search?q=AT%26T%20caf%C3%A9&lang=en"),
              "https://example.com/search?q=AT%26T café&lang=en");
    const std::string reserved = "%3B%2F%3F%3A%40%26%3D%2B%24%2C%23";
    EXPECT_EQ(decode("$decodeUrl", reserved), reserved);
    EXPECT_EQ(decode("$decodeUrl", "%3b%2f"), "%3b%2f");
    EXPECT_EQ(decode("$decodeUrl", "%2526%25%21%27%28%29%2A"), "%26%!'()*");
    EXPECT_EQ(decode("$decodeUrl", "%00"), std::string(1, '\0'));
    EXPECT_EQ(decode("$decodeUrlComponent", reserved), ";/?:@&=+$,#");
    // A plus sign is not a space
    EXPECT_EQ(decode("$decodeUrl", "a+b%20c"), "a+b c");
    EXPECT_EQ(decode("$decodeUrlComponent", "a+b%2Bc"), "a+b+c");
    // so $encodeUrl doesn't write a space as one, with or without a query
    EXPECT_EQ(decode("$encodeUrl", "a b+c/é"), "a%20b+c/%C3%A9");
    EXPECT_EQ(decode("$encodeUrl", "http://x.com/a b?q=c d"), "http://x.com/a%20b?q=c%20d");
    EXPECT_EQ(evalExpr("$decodeUrl($encodeUrl('a b+c'))"), "a b+c");
}

TEST_F(StringTest, decodeMalformedUrl) {
    for (const std::string function : {"$decodeUrl", "$decodeUrlComponent"}) {
        for (const std::string url :
             {// not two hex digits
              "%", "%4", "a%", "%4g", "%g4", "%+5", "% 5", "%0x",
              // incomplete UTF-8 characters
              "%C3", "%C3a", "%C3%41", "%C3%2F", "%E0%2F", "%E6%97", "%F0%2F", "%F0%41%41%41",
              // bytes that can't start a character, and a byte that isn't escaped
              "%80", "%F8%80%80%80", "%FF", "%C3\u00a9",
              // overlong forms, a surrogate, and a code point above U+10FFFF
              "%C0%AF", "%E0%80%80", "%ED%A0%80", "%F4%90%80%80"}) {
            try {
                Jsonata(function + "($)").evaluate(nlohmann::ordered_json(url));
                ADD_FAILURE() << "Expected JException for " << function << " " << url;
            } catch (const JException& ex) {
                EXPECT_EQ(ex.getError(), "D3140") << function << " " << url;
            } catch (const std::exception& ex) {
                ADD_FAILURE() << function << " " << url << ": " << ex.what();
            }
        }
        EXPECT_EQ(Jsonata(function + "('%C3%A9%e6%97%a5%F0%9F%98%80%F4%8F%BF%BFé')").evaluate(nullptr),
                  "é日😀\U0010FFFFé");
    }
}

TEST_F(StringTest, encodeUrlOfAnyString) {
    for (const std::string function : {"$encodeUrl", "$encodeUrlComponent"}) {
        // A surrogate can't be encoded
        for (const std::string text : {R"('a\udc00')", R"('\ude00b')", "$base64decode('8A==')"}) {
            try {
                Jsonata(function + "(" + text + ")").evaluate(nullptr);
                ADD_FAILURE() << "Expected JException for " << function << " " << text;
            } catch (const JException& ex) {
                EXPECT_EQ(ex.getError(), "D3140") << function << " " << text;
            }
        }
        // The first bytes of U+D000 are like those of a surrogate
        EXPECT_EQ(evalExpr(function + "('\xED\x80\x80')"), "%ED%80%80");
        EXPECT_EQ(evalExpr(function + R"(('a\u0000b'))"), "a%00b");
    }
}

// With the address sanitizer, these fail if a byte after the string is read
TEST_F(StringTest, incompleteCharacters) {
    const std::string text(46, 'a');
    // 46 letters and the first byte of a character of four bytes, which counts
    // as a character
    const std::string decoded =
        "$base64decode('YWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYWFhYfA=')";
    EXPECT_EQ(evalExpr("$length(" + decoded + ")"), 47);
    EXPECT_EQ(evalExpr("$substring(" + decoded + ", 0, 46)"), text);
    EXPECT_EQ(evalExpr("$substring(" + decoded + ", -3, 2)"), "aa");
    EXPECT_EQ(evalExpr("$length($substring(" + decoded + ", 46))"), 1);
    EXPECT_EQ(evalExpr("$length($pad(" + decoded + ", 50))"), 50);
    EXPECT_EQ(evalExpr("$length($pad('b', -50, " + decoded + "))"), 50);
    // The bytes after the first one are not skipped
    EXPECT_EQ(evalExpr("$substring($base64decode('8GFiYw=='), 1)"), "abc");
    // A length that goes past the end
    EXPECT_EQ(Jsonata("$substring($, 46, 47)").evaluate(nlohmann::ordered_json(text + "b")), "b");
    EXPECT_EQ(evalExpr("$substring('é日😀', 1, 3)"), "日😀");
    // Surrogates are characters
    EXPECT_EQ(evalExpr(R"($length('a\ude00b'))"), 3);

    for (const std::string expression :
         std::vector<std::string>{"\xF0", "'" + text + "\xF0", "'" + text + "\xE6\x97", "'\xE9'",
                                  "/* \xFF */ 1", "'\x80'"}) {
        try {
            Jsonata jsonata(expression);
            ADD_FAILURE() << "Expected JException";
        } catch (const JException& ex) {
            EXPECT_EQ(ex.getError(), "S0201");
        }
    }
}

TEST_F(StringTest, formatNumberRounding) {
    const std::vector<std::tuple<double, std::string, std::string>> cases = {
        // Halves are rounded to even, as in $round
        {2.5, "0", "2"}, {3.5, "0", "4"}, {-3.5, "0", "-4"}, {0.5, "0", "0"},
        {0.125, "0.00", "0.12"}, {2.51, "0", "3"}, {999.5, "#,##0", "1,000"},
        // The decimal digits count, not the binary value
        {1.115, "0.00", "1.12"}, {2.345, "0.00", "2.34"}, {0.575, "0.00", "0.58"},
        {0.125, "0%", "12%"}, {0.0035, "0‰", "4‰"},
        // 0.575 * 100 is less than 57.5, as in JavaScript
        {0.575, "0%", "57%"},
        {0.004, "0.00", "0.00"}, {0.0004, "0.00", "0.00"}, {0, "0.00", "0.00"},
        {1e21, "0%", "100000000000000000000000%"},
        {-1e308, "0.00%", "-Infinity%"},
        {123456789012345680000.0, "0", "123456789012345680000"},
        // The mantissa of an exponent
        {0.125, "0.0e0", "1.2e-1"}, {-5.85, "0.0e0", "-5.8e0"}, {9.95, "0.0e0", "1.0e1"},
        {9999, "00.0e0", "10.0e3"}, {0.995, ".00e0", ".10e1"}, {0, "0.0e0", "0.0e0"},
        {5e-324, "0.0e0", "5.0e-324"},
        // Powers of two, where the nearest decimal with the fewest digits reads
        // back as another number
        {0x1p-24, "0.000000000000000e0", "5.960464477539063e-8"},
        {0x1p89, "0.00", "618970019642690200000000000.00"}};
    for (const auto& [value, picture, expected] : cases) {
        const nlohmann::ordered_json input = {{"v", value}, {"p", picture}};
        EXPECT_EQ(Jsonata("$formatNumber(v, p)").evaluate(input), expected)
            << value << " " << picture;
    }
}

} // namespace jsonata
