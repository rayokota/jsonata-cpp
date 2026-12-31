#include <gtest/gtest.h>
#include <jsonata/Jsonata.h>
#include <nlohmann/json.hpp>
#include <jsonata/JException.h>
#include <memory>
#include <string>
#include <vector>
#include <functional>

namespace jsonata {

class SignatureTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Setup code if needed
    }

    void TearDown() override {
        // Cleanup code if needed
    }
};

TEST_F(SignatureTest, testParametersAreConvertedToArrays) {
    Jsonata expr("$greet(1,null,3)");

    JFunction greetFn;
    greetFn.signature = std::make_shared<utils::Signature>("<a?a?a?a?>", "greet");
    greetFn.implementation = [](const Utils::JList& args, const std::any&, std::shared_ptr<Frame>) -> std::any {
        auto formatOne = [](const std::any& a) -> std::string {
            if (a.type() == typeid(Utils::JList)) {
                const auto& arr = std::any_cast<Utils::JList>(a);
                if (arr.empty()) return "[null]";
                const auto& el = arr[0];
                if (!el.has_value() || Utils::isNullValue(el)) return "[null]";
                if (el.type() == typeid(double)) return "[" + std::to_string(static_cast<int>(std::any_cast<double>(el))) + "]";
                if (el.type() == typeid(long long)) return "[" + std::to_string(std::any_cast<long long>(el)) + "]";
                if (el.type() == typeid(long)) return "[" + std::to_string(std::any_cast<long>(el)) + "]";
                if (el.type() == typeid(int)) return "[" + std::to_string(std::any_cast<int>(el)) + "]";
                if (el.type() == typeid(std::nullptr_t)) return "[null]";
            }
            return "[]";
        };

        std::string out = "[";
        for (size_t i = 0; i < 4; ++i) {
            if (i > 0) out += ", ";
            out += (i < args.size()) ? formatOne(args[i]) : std::string("[null]");
        }
        out += "]";
        return out;
    };
    expr.registerFunction("greet", greetFn);

    auto result = expr.evaluate(nullptr);
    ASSERT_TRUE(result.is_string());
    EXPECT_EQ(result.get<std::string>(), "[[1], [null], [3], [null]]");
}

TEST_F(SignatureTest, testNullArgument) {
    // null is a value, not a missing argument
    const auto input = nlohmann::ordered_json::parse(R"({"a":null,"b":[null,1]})");
    for (const std::string f : {"$sum", "$max", "$min", "$average", "$join", "$merge"}) {
        for (const std::string& e :
             {f + "(a)", f + "(null)", f + "(b)", f + "(b[0])", "a ~> " + f, "a ~> " + f + "()"}) {
            try {
                Jsonata(e).evaluate(input);
                ADD_FAILURE() << e;
            } catch (const JException& ex) {
                EXPECT_EQ(ex.getError(), "T0412") << e;
            }
        }
        // a missing argument is still allowed
        EXPECT_TRUE(Jsonata(f + "(missing)").evaluate(input).is_null()) << f;
    }
    EXPECT_EQ(Jsonata("$count(a)").evaluate(input).dump(), "1");
    EXPECT_EQ(Jsonata("function($x)<l:l>{[$x]}(a)").evaluate(input).dump(), "[null]");
    EXPECT_THROW(Jsonata("function($x)<n:n>{$x}(a)").evaluate(input), JException);
}

TEST_F(SignatureTest, testCallbackArgumentsAreValidated) {
    const auto input = nlohmann::ordered_json::parse(R"({"b":{"x":"p","y":"q"}})");
    const std::vector<std::vector<std::string>> errors = {
        {"$map([null,1,'x'], $floor)", "T0410", "floor"},
        {"$map(['x'], $abs)", "T0410", "abs"},
        {"$map([1], $uppercase)", "T0410", "uppercase"},
        {"$map(['x'], $sum)", "T0412", "sum"},
        {"$map([null], $max)", "T0412", "max"},
        {"$filter([1], $length)", "T0410", "length"},
        {"$single([1], $length)", "T0410", "length"},
        {"$each({'k':1}, $uppercase)", "T0410", "uppercase"},
        {"$sift({'k':1}, $uppercase)", "T0410", "uppercase"}};
    for (const auto& c : errors) {
        try {
            Jsonata(c[0]).evaluate(input);
            ADD_FAILURE() << c[0];
        } catch (const JException& e) {
            EXPECT_EQ(e.getError(), c[1]) << c[0];
            EXPECT_NE(std::string(e.what()).find(c[2]), std::string::npos)
                << c[0] << ": " << e.what();
        }
    }
    const std::vector<std::vector<std::string>> results = {
        {"$map(['a','b'], $uppercase)", R"(["A","B"])"},
        {"$map([1.5,-2.5], $floor)", "[1,-3]"},
        {"$map([1,2], $sum)", "[1,2]"},
        {"$map([true,false], $reverse)", "[[true],[false]]"},
        {"$map([2,3], $power)", "[1,3]"},
        {"$each(b, $substringBefore)", R"(["p","q"])"},
        {"$reduce([2,3,2], $power)", "64"}};
    for (const auto& c : results) {
        EXPECT_EQ(Jsonata(c[0]).evaluate(input).dump(), c[1]) << c[0];
    }
}

TEST_F(SignatureTest, testAppliedSingleValueIsConvertedToArray) {
    const auto input = nlohmann::ordered_json::parse(R"({"a":true})");
    for (const std::string e : {"true ~> $reverse", "a ~> $reverse", "a ~> $reverse()", "$reverse(a)", "a ~> $sort"}) {
        EXPECT_EQ(Jsonata(e).evaluate(input).dump(), "[true]") << e;
    }
}

TEST_F(SignatureTest, testError) {
    Jsonata expr("$foo()");

    JFunction fooFn;
    fooFn.signature = std::make_shared<utils::Signature>("(sao)", "foo");
    fooFn.implementation = [](const Utils::JList&, const std::any&, std::shared_ptr<Frame>) -> std::any {
        return std::any{};
    };
    expr.registerFunction("foo", fooFn);

    EXPECT_THROW(expr.evaluate(nullptr), jsonata::JException);
    EXPECT_THROW(expr.evaluate(nlohmann::ordered_json(true)), jsonata::JException);
}

TEST_F(SignatureTest, testVarArg) {
    Jsonata expression("$sumvar(1,2,3)");

    JFunction sumFn;
    sumFn.signature = std::make_shared<utils::Signature>("<n+:n>", "sumvar");
    sumFn.implementation = [](const Utils::JList& args, const std::any&, std::shared_ptr<Frame>) -> std::any {
        long long sum = 0;
        for (const auto& a : args) {
            if (!a.has_value()) continue;
            if (a.type() == typeid(double)) sum += static_cast<long long>(std::any_cast<double>(a));
            else if (a.type() == typeid(long long)) sum += std::any_cast<long long>(a);
            else if (a.type() == typeid(long)) sum += std::any_cast<long>(a);
            else if (a.type() == typeid(int)) sum += std::any_cast<int>(a);
        }
        return sum;
    };
    expression.registerFunction("sumvar", sumFn);

    auto result = expression.evaluate(nullptr);
    ASSERT_TRUE(result.is_number_integer());
    EXPECT_EQ(result.get<long long>(), 6);
}

TEST_F(SignatureTest, testVarArgMany) {
    Jsonata expr("$customArgs('test',[1,2,3,4],3)");

    JFunction customArgsFn;
    customArgsFn.signature = std::make_shared<utils::Signature>("<sa<n>n:s>", "customArgs");
    customArgsFn.implementation = [](const Utils::JList& args, const std::any&, std::shared_ptr<Frame>) -> std::any {
        std::string out = "[";
        for (size_t i = 0; i < args.size(); ++i) {
            if (i > 0) out += ", ";
            const auto& a = args[i];
            if (!a.has_value()) {
                out += "null";
            } else if (a.type() == typeid(std::string)) {
                out += std::any_cast<std::string>(a);
            } else if (a.type() == typeid(double)) {
                auto v = std::any_cast<double>(a);
                if (v == static_cast<long long>(v))
                    out += std::to_string(static_cast<long long>(v));
                else
                    out += std::to_string(v);
            } else if (a.type() == typeid(long long)) {
                out += std::to_string(std::any_cast<long long>(a));
            } else if (a.type() == typeid(Utils::JList)) {
                const auto& arr = std::any_cast<Utils::JList>(a);
                out += "[";
                for (size_t j = 0; j < arr.size(); ++j) {
                    if (j > 0) out += ", ";
                    const auto& el = arr[j];
                    if (el.type() == typeid(double)) {
                        auto v = std::any_cast<double>(el);
                        if (v == static_cast<long long>(v))
                            out += std::to_string(static_cast<long long>(v));
                        else
                            out += std::to_string(v);
                    } else if (el.type() == typeid(long long)) {
                        out += std::to_string(std::any_cast<long long>(el));
                    }
                }
                out += "]";
            }
        }
        out += "]";
        return out;
    };
    expr.registerFunction("customArgs", customArgsFn);

    auto result = expr.evaluate(nullptr);
    ASSERT_TRUE(result.is_string());
    EXPECT_EQ(result.get<std::string>(), "[test, [1, 2, 3, 4], 3]");
}

} // namespace jsonata
