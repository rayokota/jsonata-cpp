#include <gtest/gtest.h>
#include <jsonata/JException.h>
#include <jsonata/Jsonata.h>

#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

// A transform (`|pattern|update,delete|`) closes over the environment it is
// defined in, so its clauses can refer to enclosing variables. Expected
// results match the JavaScript reference implementation.

namespace jsonata {
namespace {

using nlohmann::ordered_json;

ordered_json eval(const std::string& expression,
                  const ordered_json& input = nullptr) {
    return Jsonata(expression).evaluate(input);
}

TEST(TransformClosureTest, updateSeesBlockVariable) {
    EXPECT_EQ(eval(R"(($v := 2; {"x": 1} ~> |$|{"y": $v}|))"),
              ordered_json::parse(R"({"x": 1, "y": 2})"));
}

TEST(TransformClosureTest, boundTransformSeesBlockVariable) {
    EXPECT_EQ(eval(R"(($v := 2; $t := |$|{"y": $v}|; $t({"x": 1})))"),
              ordered_json::parse(R"({"x": 1, "y": 2})"));
}

TEST(TransformClosureTest, patternSeesBlockVariable) {
    EXPECT_EQ(
        eval(
            R"(($p := "b"; {"a": {"n": 1}, "b": {"n": 2}} ~> |$lookup($, $p)|{"hit": true}|))"),
        ordered_json::parse(R"({"a": {"n": 1}, "b": {"n": 2, "hit": true}})"));
}

TEST(TransformClosureTest, deleteSeesBlockVariable) {
    EXPECT_EQ(eval(R"(($k := "x"; {"x": 1, "y": 2} ~> |$|{}, $k|))"),
              ordered_json::parse(R"({"y": 2})"));
}

// Variables are resolved where the transform was defined, not where it is
// called.
TEST(TransformClosureTest, lexicalScope) {
    EXPECT_EQ(
        eval(R"(($v := 1; $t := |$|{"y": $v}|; ($v := 2; $t({"x": 1}))))"),
        ordered_json::parse(R"({"x": 1, "y": 1})"));
}

TEST(TransformClosureTest, seesEnclosingLambdaParameter) {
    EXPECT_EQ(
        eval(
            R"(($f := function($v){ |$|{"y": $v}| }; $g := $f(3); $g({"x": 1})))"),
        ordered_json::parse(R"({"x": 1, "y": 3})"));
}

TEST(TransformClosureTest, seesRootInput) {
    EXPECT_EQ(eval(R"(o ~> |$|{"y": $$.r}|)",
                   ordered_json::parse(R"({"r": 9, "o": {"x": 1}})")),
              ordered_json::parse(R"({"x": 1, "y": 9})"));
}

// Only the objects that the pattern matches are changed, not others that are
// equal to them.
TEST(TransformTest, equalObjects) {
    const auto input = ordered_json::parse(
        R"({"x": {"p": 1}, "y": {"p": 1}, "z": [{"p": 1}, {"p": 1}]})");
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"$ ~> |y|{'q': 1}|",
         R"({"x":{"p":1},"y":{"p":1,"q":1},"z":[{"p":1},{"p":1}]})"},
        {"$ ~> |y|{}, 'p'|", R"({"x":{"p":1},"y":{},"z":[{"p":1},{"p":1}]})"},
        {"$ ~> |z[1]|{'q': 1}|",
         R"({"x":{"p":1},"y":{"p":1},"z":[{"p":1},{"p":1,"q":1}]})"},
        {"$ ~> |z|{'q': p}, 'p'|",
         R"({"x":{"p":1},"y":{"p":1},"z":[{"q":1},{"q":1}]})"},
        {"$ ~> |$lookup($, 'y')|{'q': 1}|",
         R"({"x":{"p":1},"y":{"p":1,"q":1},"z":[{"p":1},{"p":1}]})"},
        // The second match sees what the first one changed
        {"$ ~> |[y, y]|{'p': p + 1}|",
         R"({"x":{"p":1},"y":{"p":3},"z":[{"p":1},{"p":1}]})"},
        {"$ ~> |[y, $]|{'q': $count($keys($))}|",
         R"({"x":{"p":1},"y":{"p":1,"q":1},"z":[{"p":1},{"p":1}],"q":3})"},
        // Objects that are not in the copy
        {"$ ~> |{'p': 1}|{'q': 1}|", input.dump()},
        {"$ ~> |$$.y|{'q': 1}|", input.dump()}};
    for (const auto& [expression, expected] : cases) {
        EXPECT_EQ(eval(expression, input).dump(), expected) << expression;
    }
}

// The ids that tell equal objects apart are not visible in the pattern
TEST(TransformTest, patternSeesPlainObjects) {
    const auto input =
        ordered_json::parse(R"({"x": {"p": 1}, "y": {"p": 1}, "e": {}})");
    const std::string changed = R"({"x":{"p":1},"y":{"p":1,"q":1},"e":{}})";
    for (const std::string condition :
         {"x = y", "$string(x) = '{\"p\":1}'", "$not($boolean(e))",
          "$keys(x) = 'p'", "$count(x.*) = 1", "$count(**) = 6",
          "$count($spread(x)) = 1", "$merge([x, e]) = {'p': 1}",
          "$count($each(x, function($v) { $v })) = 1",
          "$sift(x, function($v) { $v != 1 }) ~> $exists() ~> $not()",
          "$count($distinct([x, y])) = 1", "$string($) = $string($$)"}) {
        const std::string expression =
            "$ ~> |" + condition + " ? y|{'q': 1}|";
        EXPECT_EQ(eval(expression, input).dump(), changed) << expression;
    }
    EXPECT_EQ(eval("($t := $ ~> |$v := y|{'q': $string($v)}|; $t.y.q)", input),
              "{\"p\":1}");
}

// A registered function gets plain objects, and can return one to change
TEST(TransformTest, registeredFunctionInPattern) {
    Jsonata expression("$ ~> |$second($)|{'q': 1}|");
    size_t size = 0;
    expression.registerFunction("second", [&](const Utils::JList& args) {
        const auto object =
            std::any_cast<nlohmann::ordered_map<std::string, std::any>>(args[0]);
        size = object.size();
        return object.at("y");
    });
    EXPECT_EQ(expression
                  .evaluate(ordered_json::parse(
                      R"({"x": {"p": 1}, "y": {"p": 2}})"))
                  .dump(),
              R"({"x":{"p":1},"y":{"p":2,"q":1}})");
    EXPECT_EQ(size, 2u);
}

// An object that an update adds elsewhere is still the same object, as in
// jsonata-js.
TEST(TransformTest, updateReusesObjects) {
    const auto input = ordered_json::parse(R"({"x": {"p": 1}})");
    EXPECT_EQ(eval("$ ~> |[$, x]|{'x': x, 'q': 1}|", input).dump(),
              R"({"x":{"p":1,"q":1},"q":1})");
    EXPECT_EQ(eval("$ ~> |[$, x]|{'z': x, 'q': 1}|", input).dump(),
              R"({"x":{"p":1,"q":1},"z":{"p":1,"q":1},"q":1})");
    EXPECT_EQ(eval("$ ~> |[$, x]|{'z': x}, 'p'|", input).dump(),
              R"({"x":{},"z":{}})");
    // A variable or function that the pattern has set has the current object
    EXPECT_EQ(
        eval("$ ~> |$v := [x, $]|$exists(p) ? {'p': 2} : {'y': $v[0]}|", input)
            .dump(),
        R"({"x":{"p":2},"y":{"p":2}})");
    EXPECT_EQ(
        eval("$ ~> |$v := [x, $]|$exists(p) ? {'p': 2} : {'y': $v[0].p}|", input)
            .dump(),
        R"({"x":{"p":2},"y":2})");
    EXPECT_EQ(
        eval("$ ~> |[$f := function() { x }, x, $]"
             "[$type($) = 'object']|$exists(p) ? {'p': 2} : {'y': $f()}|",
             input)
            .dump(),
        R"({"x":{"p":2},"y":{"p":2}})");
    // Also if the update sets other variables
    EXPECT_EQ(eval("$ ~> |$v := [x, x, $]|$w := {'p': $v[0].p + 1}|", input)
                  .dump(),
              R"({"x":{"p":3},"p":4})");
    // The update is the object itself
    EXPECT_EQ(eval("$ ~> |[$, x]|$$.x ? x|", input).dump(),
              R"({"x":{"p":1},"p":1})");
    EXPECT_EQ(eval("$ ~> |$|{'self': $}|", input).dump(),
              R"({"x":{"p":1},"self":{"x":{"p":1}}})");
}

TEST(TransformTest, nestedTransformKeepsOuterMatch) {
    EXPECT_EQ(eval("$ ~> |($v := y; $ ~> |x|{}|; $v)|{'q': 1}|",
                   ordered_json::parse(R"({"x": {"p": 1}, "y": {"p": 1}})"))
                  .dump(),
              R"({"x":{"p":1},"y":{"p":1,"q":1}})");
}

// The ids are not visible after the transform either
TEST(TransformTest, functionDefinedInPattern) {
    const auto input = ordered_json::parse(R"({"y": {"p": 1}})");
    EXPECT_EQ(eval("($ ~> |$f := function() { y }|{}|; $f())", input).dump(),
              R"({"p":1})");
    EXPECT_EQ(Jsonata("($ ~> |$f := function() { y }|{}|; $f())")
                  .evaluate(nlohmann::json::parse(R"({"y": {"p": 1}})"))
                  .dump(),
              R"({"p":1})");
}

// The entry with the id can't be looked up or deleted by its key
TEST(TransformTest, keyOfTheId) {
    const auto input = ordered_json::parse(R"({"y": {"p": 1}})");
    // This is "\xFFid", which is not valid UTF-8
    EXPECT_EQ(eval("$ ~> |$exists($lookup($, $base64decode('/2lk'))) ? y"
                   "|{'q': 1}|",
                   input),
              input);
    EXPECT_EQ(eval("$ ~> |[y, y]|{'p': p + 1}, $base64decode('/2lk')|", input)
                  .dump(),
              R"({"y":{"p":3}})");
}

// The ids are not stored under a key that the data can have
TEST(TransformTest, controlCharacterInKey) {
    const auto input = ordered_json{{"\x01id", {{"p", 1}}}};
    const auto expected = ordered_json{{"\x01id", {{"p", 1}, {"q", 1}}}};
    EXPECT_EQ(eval("$ ~> |$lookup($, '\\u0001id')|{'q': 1}|", input), expected);
    EXPECT_EQ(eval("$ ~> |$exists($lookup($, '\\u0001id')) ? y|{'q': 1}|",
                   ordered_json{{"y", {{"p", 1}}}}),
              (ordered_json{{"y", {{"p", 1}}}}));
}

// An object that a registered function doesn't return is not looked for
TEST(TransformTest, registeredFunctionReturnsOtherValue) {
    const auto input =
        ordered_json::parse(R"({"x": {"p": 1}, "y": {"p": 1}})");
    Jsonata expression("$ ~> |($noop($); $$.y)|{'q': 1}|");
    expression.registerFunction(
        "noop", [](const Utils::JList&) { return std::any(true); });
    EXPECT_EQ(expression.evaluate(input), input);
}

TEST(TransformTest, registeredFunctionReturnsEqualObjects) {
    Jsonata expression("$ ~> |$same(z)|{'q': p}|");
    expression.registerFunction(
        "same", [](const Utils::JList& args) { return args[0]; });
    EXPECT_EQ(
        expression
            .evaluate(ordered_json::parse(R"({"z": [{"p": 1}, {"p": 1}]})"))
            .dump(),
        R"({"z":[{"p":1,"q":1},{"p":1,"q":1}]})");
}

// What a registered function returns is not changed
TEST(TransformTest, registeredFunctionReturnsOtherOrder) {
    using Object = nlohmann::ordered_map<std::string, std::any>;
    Jsonata expression(
        "$ ~> |($r := $reverse_(x); $string($r) = '{\"b\":{\"c\":2},\"a\":1}'"
        " ? [$r, $r.b])|{'q': 1}|");
    expression.registerFunction("reverse_", [](const Utils::JList& args) {
        const auto object = std::any_cast<Object>(args[0]);
        Object result;
        result["b"] = object.at("b");
        result["a"] = object.at("a");
        return std::any(result);
    });
    EXPECT_EQ(
        expression
            .evaluate(ordered_json::parse(R"({"x": {"a": 1, "b": {"c": 2}}})"))
            .dump(),
        R"({"x":{"a":1,"b":{"c":2,"q":1},"q":1}})");
}

// Values are searched for ids only in an evaluation with a transform
TEST(TransformTest, idsAreForgotten) {
    EXPECT_FALSE(Utils::objectIdsUsed());
    eval("$ ~> |$|{'q': 1}|", ordered_json::object());
    EXPECT_FALSE(Utils::objectIdsUsed());
    EXPECT_THROW(eval("$ ~> |$|1|", ordered_json::object()), JException);
    EXPECT_FALSE(Utils::objectIdsUsed());
}

// A registered function sees plain objects in the variables, the input and
// errors
TEST(TransformTest, registeredFunctionReadsVariable) {
    using Object = nlohmann::ordered_map<std::string, std::any>;
    Jsonata expression(
        "$ ~> |($v := y; $probe($v); $v)|($v := $; {'q': $probe(1)})|");
    std::vector<size_t> sizes;
    JFunction probe;
    probe.implementation = [&](const Utils::JList&, const std::any& input,
                               std::shared_ptr<Frame> environment) -> std::any {
        sizes.push_back(
            std::any_cast<Object>(environment->lookup("v")).size());
        sizes.push_back(
            std::any_cast<Object>(environment->getBindings().at("v")).size());
        sizes.push_back(std::any_cast<Object>(input).size());
        return 1;
    };
    expression.registerFunction("probe", probe);
    EXPECT_EQ(
        expression.evaluate(ordered_json::parse(R"({"y": {"p": 1}})")).dump(),
        R"({"y":{"p":1,"q":1}})");
    EXPECT_EQ(sizes, (std::vector<size_t>(6, 1)));

    try {
        eval("$ ~> |y|[$]|", ordered_json::parse(R"({"y": {"p": 1}})"));
        FAIL() << "expected T2011";
    } catch (const JException& e) {
        EXPECT_EQ(e.getError(), "T2011");
        const auto value = Utils::arrayify(e.getCurrent());
        EXPECT_EQ(std::any_cast<Object>(value[0]).size(), 1u);
    }
}

}  // namespace
}  // namespace jsonata
