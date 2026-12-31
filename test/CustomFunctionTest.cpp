#include <gtest/gtest.h>
#include <limits>
#include <type_traits>
#include <jsonata/Jsonata.h>
#include <nlohmann/json.hpp>
#include <jsonata/JException.h>
#include <jsonata/Functions.h>
#include <vector>
#include <memory>
#include <functional>

namespace jsonata {

class CustomFunctionTest : public ::testing::Test {
protected:
    void SetUp() override {}
    void TearDown() override {}
};

TEST_F(CustomFunctionTest, testSupplier) {
    Jsonata expression("$greet()");
    // Register zero-arg function via typed overload
    expression.registerFunction<std::string>("greet", []() { return std::string("Hello world"); });
    auto result = expression.evaluate(nullptr);
    ASSERT_TRUE(result.is_string());
    EXPECT_EQ(result.get<std::string>(), "Hello world");
}

TEST_F(CustomFunctionTest, testEval) {
    Jsonata expression("$eval('$greet()')");
    expression.registerFunction<std::string>("greet", []() { return std::string("Hello world"); });
    auto result = expression.evaluate(nullptr);
    ASSERT_TRUE(result.is_string());
    EXPECT_EQ(result.get<std::string>(), "Hello world");
}

TEST_F(CustomFunctionTest, testEvalWithParams) {
    Jsonata expression("($eval('$greet()'))");
    expression.registerFunction<std::string>("greet", []() { return std::string("Hello world"); });
    auto result = expression.evaluate(nullptr);
    ASSERT_TRUE(result.is_string());
    EXPECT_EQ(result.get<std::string>(), "Hello world");
}

TEST_F(CustomFunctionTest, testUnary) {
    Jsonata expression("$echo(123)");
    expression.registerFunction<int64_t,int64_t>("echo", [](int64_t x) { return x; });
    auto result = expression.evaluate(nullptr);
    ASSERT_TRUE(result.is_number());
    EXPECT_EQ(result.get<int>(), 123);
}

TEST_F(CustomFunctionTest, testBinary) {
    Jsonata expression("$add(21, 21)");
    expression.registerFunction<int64_t,int64_t,int64_t>("add", [](int64_t a, int64_t b) { return a + b; });
    auto result = expression.evaluate(nullptr);
    ASSERT_TRUE(result.is_number());
    EXPECT_EQ(result.get<int>(), 42);
}

TEST_F(CustomFunctionTest, testTernary) {
    Jsonata expression("$abc(a,b,c)");
    JFunction abc;
    abc.signature = std::make_shared<utils::Signature>("<sss:s>", "abc");
    abc.implementation = [](const Utils::JList& args, const std::any&, std::shared_ptr<Frame>) -> std::any {
        std::string a = std::any_cast<std::string>(args[0]);
        std::string b = std::any_cast<std::string>(args[1]);
        std::string c = std::any_cast<std::string>(args[2]);
        return a + b + c;
    };
    expression.registerFunction("abc", abc);

    nlohmann::ordered_json data = {{"a","a"},{"b","b"},{"c","c"}};
    auto result = expression.evaluate(data);
    ASSERT_TRUE(result.is_string());
    EXPECT_EQ(result.get<std::string>(), "abc");
}

TEST_F(CustomFunctionTest, testLambdaSignatureError) {
    Jsonata expression("$append(1, 2)");
    // Register JFunction without signature; inside will cast wrongly to force error
    JFunction append;
    append.implementation = [](const Utils::JList& args, const std::any&, std::shared_ptr<Frame>) -> std::any {
        int a = 0; bool b = false;
        if (!args.empty()) {
            if (args[0].type() == typeid(double)) a = static_cast<int>(std::any_cast<double>(args[0]));
            else if (args[0].type() == typeid(long long)) a = static_cast<int>(std::any_cast<long long>(args[0]));
            else if (args[0].type() == typeid(int)) a = std::any_cast<int>(args[0]);
        }
        // Force bad cast for the second arg
        try { b = std::any_cast<bool>(args[1]); }
        catch (const std::bad_any_cast&) { throw std::runtime_error("ClassCastException equivalent"); }
        return std::to_string(a) + (b ? "true" : "false");
    };
    expression.registerFunction("append", append);
    EXPECT_THROW(expression.evaluate(nullptr), std::runtime_error);
}

TEST_F(CustomFunctionTest, testJFunctionSignatureError) {
    Jsonata expression("$append(1, 2)");
    JFunction append;
    append.signature = std::make_shared<utils::Signature>("<nb:s>", "append");
    append.implementation = [](const Utils::JList& args, const std::any&, std::shared_ptr<Frame>) -> std::any {
        return std::string();
    };
    expression.registerFunction("append", append);

    try {
        expression.evaluate(nullptr);
        FAIL() << "Expected JException";
    } catch (const JException& ex) {
        EXPECT_EQ(ex.getError(), "T0410");
        // expected holds function name as std::any
        auto expectedAny = ex.getExpected();
        std::string expectedStr;
        try { expectedStr = std::any_cast<std::string>(expectedAny); } catch (...) { expectedStr = ""; }
        EXPECT_EQ(expectedStr, std::string("append"));
    }
}

namespace {

// All the ways to pass a function or value of the host to an expression
template <typename T>
void expectNumber(const std::string& type) {
    const auto one = [](const Utils::JList&) -> std::any { return static_cast<T>(1); };
    const auto nested = [](const Utils::JList&) -> std::any {
        nlohmann::ordered_map<std::string, std::any> object;
        object["a"] = std::vector<std::any>{static_cast<T>(1), static_cast<T>(0)};
        return object;
    };
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"$sort([1,2], function($l, $r) { $f() })", "[2,1]"},
        {"$filter([1,2], function($v) { $f() })", "[1,2]"},
        {"$map([1], $f)", "1"},
        {"$boolean($f())", "true"},
        {"$f() ? 'y' : 'n'", R"("y")"},
        {"$f() = 1", "true"},
        {"$f() + 1", "2"},
        {"$string($f())", R"("1")"},
        {"$type($f())", R"("number")"},
        {"$nested().a = [1, 0]", "true"},
        {"$string($nested())", R"("{\"a\":[1,0]}")"},
        {"$x = 1", "true"},
        {"$boolean($x)", "true"}};
    JFunction f;
    f.implementation = [one](const Utils::JList& args, const std::any&, std::shared_ptr<Frame>) {
        return one(args);
    };
    JFunction nestedFunction;
    nestedFunction.implementation = [nested](const Utils::JList& args, const std::any&,
                                             std::shared_ptr<Frame>) { return nested(args); };
    for (const auto& [text, expected] : cases) {
        Jsonata registered(text);
        registered.registerFunction("f", f);
        registered.registerFunction("nested", nested);
        registered.assign("x", static_cast<T>(1));
        EXPECT_EQ(registered.evaluate(nullptr).dump(), expected) << type << " " << text;

        Jsonata bound(text);
        auto bindings = bound.createFrame();
        bindings->bind("f", f);
        bindings->bind("nested", nestedFunction);
        bindings->bind("x", static_cast<T>(1));
        EXPECT_EQ(bound.evaluate(nlohmann::ordered_json(nullptr), bindings).dump(), expected)
            << type << " " << text;
    }
}

}  // namespace

TEST_F(CustomFunctionTest, numberTypes) {
    expectNumber<short>("short");
    expectNumber<unsigned short>("unsigned short");
    expectNumber<int>("int");
    expectNumber<unsigned int>("unsigned int");
    expectNumber<long>("long");
    expectNumber<unsigned long>("unsigned long");
    expectNumber<long long>("long long");
    expectNumber<unsigned long long>("unsigned long long");
    expectNumber<float>("float");
    expectNumber<double>("double");
}

namespace {

template <typename T>
nlohmann::ordered_json callTyped(const std::string& text) {
    Jsonata expression(text);
    expression.registerFunction<T>("produce", []() { return static_cast<T>(1); });
    expression.registerFunction<T, T>("f", [](T value) {
        static_assert(std::is_same_v<decltype(value), T>);
        return value;
    });
    expression.registerFunction<const T&, T>("byReference", [](const T& value) { return value; });
    expression.registerFunction<T, T, T>("f2", [](T a, T b) { return static_cast<T>(a + b); });
    expression.registerFunction<T, T, T, T>(
        "f3", [](T a, T b, T c) { return static_cast<T>(a + b + c); });
    expression.registerFunction<T, T, T, T, T>(
        "f4", [](T a, T b, T c, T d) { return static_cast<T>(a + b + c + d); });
    expression.assign("x", static_cast<T>(1));
    return expression.evaluate(nlohmann::ordered_json::parse(R"({"a":1})"));
}

template <typename T>
void expectResult(const std::string& text, const std::string& expected, const std::string& type) {
    EXPECT_EQ(callTyped<T>(text).dump(), expected) << type << " " << text;
}

template <typename T>
void expectArgumentError(const std::string& text, const std::string& type) {
    try {
        const auto result = callTyped<T>(text);
        ADD_FAILURE() << type << " " << text << " returned " << result.dump();
    } catch (const JException& ex) {
        EXPECT_EQ(ex.getError(), "T0410") << type << " " << text;
    }
}

template <typename T>
void expectNumberArguments(const std::string& type) {
    for (const std::string text :
         {"$f($produce())", "$f($x)", "$f(1)", "$f(a)", "$f(1.0)", "$f(0.5 + 0.5)", "$f($number('1'))",
          "$byReference(1)", "$map([1], $f)", "1 ~> $f"}) {
        expectResult<T>(text, "1", type);
    }
    expectResult<T>("$f2(1, a)", "2", type);
    expectResult<T>("$f3(1, a, 1.0)", "3", type);
    expectResult<T>("$f4(1, a, 1.0, $x)", "4", type);
    for (const std::string text : {"$f('1')", "$f(null)", "$f(true)", "$f(missing)", "$f([1])",
                                   "$map(['x'], $f)", "'x' ~> $f", "$f2(1, 'x')"}) {
        expectArgumentError<T>(text, type);
    }
    if constexpr (std::is_integral_v<T>) {
        expectArgumentError<T>("$f(2.5)", type);
        expectArgumentError<T>("$f(1e30)", type);
        expectArgumentError<T>("$map([2.5], $f)", type);
    } else {
        expectResult<T>("$f(2.5)", "2.5", type);
    }
    if constexpr (std::is_unsigned_v<T>) {
        expectArgumentError<T>("$f(-1)", type);
    } else {
        expectResult<T>("$f(-1)", "-1", type);
    }
}

}  // namespace

TEST_F(CustomFunctionTest, nanIsFalse) {
    const std::vector<std::pair<std::string, std::string>> cases = {
        {"$sort([1,2], function($l, $r) { $nan() })", "[1,2]"},
        {"$boolean($nan())", "false"},
        {"$not($nan())", "true"},
        {"$nan() ? 1 : 2", "2"},
        {"$filter([1,2], function($v) { $nan() })", "null"}};
    for (const auto& [text, expected] : cases) {
        Jsonata expression(text);
        expression.registerFunction<double>(
            "nan", []() { return std::numeric_limits<double>::quiet_NaN(); });
        EXPECT_EQ(expression.evaluate(nullptr).dump(), expected) << text;
    }
}

TEST_F(CustomFunctionTest, typedNumberParameters) {
    expectNumberArguments<short>("short");
    expectNumberArguments<unsigned short>("unsigned short");
    expectNumberArguments<int>("int");
    expectNumberArguments<unsigned int>("unsigned int");
    expectNumberArguments<long>("long");
    expectNumberArguments<unsigned long>("unsigned long");
    expectNumberArguments<long long>("long long");
    expectNumberArguments<unsigned long long>("unsigned long long");
    expectNumberArguments<float>("float");
    expectNumberArguments<double>("double");
}

TEST_F(CustomFunctionTest, typedNumberParameterLimits) {
    expectResult<int32_t>("$f(2147483647)", "2147483647", "int32_t");
    expectResult<int32_t>("$f(-2147483648)", "-2147483648", "int32_t");
    expectArgumentError<int32_t>("$f(2147483648)", "int32_t");
    expectArgumentError<int32_t>("$f(-2147483649)", "int32_t");
    expectArgumentError<int32_t>("$f(4294967297)", "int32_t");
    expectResult<uint32_t>("$f(4294967295)", "4294967295", "uint32_t");
    expectArgumentError<uint32_t>("$f(4294967296)", "uint32_t");
    expectArgumentError<int64_t>("$f(9223372036854775808)", "int64_t");
    expectArgumentError<uint64_t>("$f(18446744073709551616)", "uint64_t");
    expectArgumentError<float>("$f(1e300)", "float");

    Jsonata expression("$consume($produce())");
    expression.registerFunction<uint64_t>(
        "produce", []() { return std::numeric_limits<uint64_t>::max(); });
    expression.registerFunction<int64_t, int64_t>("consume", [](int64_t value) { return value; });
    EXPECT_THROW(expression.evaluate(nullptr), JException);
    expression.registerFunction<uint64_t, bool>("consume", [](uint64_t value) {
        return value == std::numeric_limits<uint64_t>::max();
    });
    EXPECT_EQ(expression.evaluate(nullptr), true);
}

TEST_F(CustomFunctionTest, typedArgumentErrorNamesTheFunction) {
    for (const std::string text : {"$twice('x')", "$map(['x'], $twice)", "'x' ~> $twice"}) {
        Jsonata expression(text);
        expression.registerFunction<int, int>("twice", [](int value) { return 2 * value; });
        try {
            expression.evaluate(nullptr);
            ADD_FAILURE() << text;
        } catch (const JException& ex) {
            EXPECT_EQ(std::string(ex.what()),
                      "Argument 1 of Object twice does not match Object signature") << text;
        }
    }
}

} // namespace jsonata
