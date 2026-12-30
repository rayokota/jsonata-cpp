#include <gtest/gtest.h>
#include <jsonata/Jsonata.h>

#include <clocale>
#include <locale>
#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

namespace jsonata {

// The results must not depend on the locale of the program
class LocaleTest : public ::testing::Test {
protected:
    void SetUp() override { name_ = std::setlocale(LC_ALL, nullptr); }

    void TearDown() override {
        std::locale::global(locale_);
        std::setlocale(LC_ALL, name_.c_str());
    }

    static bool setCLocale(const std::vector<const char*>& names) {
        for (const char* name : names) {
            if (std::setlocale(LC_ALL, name)) return true;
        }
        return false;
    }

    static void checkResults() {
        const std::vector<std::pair<std::string, std::string>> cases = {
            {"1.5 + 1", "2.5"},
            {"$number('1.5')", "1.5"},
            {"$round(1234.567, 2)", "1234.57"},
            {"$string(1234.5)", "\"1234.5\""},
            {"$string(1234567.5)", "\"1234567.5\""},
            {"$string(1.5e-8)", "\"1.5e-8\""},
            {"$string(12345678901234567890)", "\"12345678901234567000\""},
            {"$string({'a': 1234567, 'b': 1.5})",
             R"("{\"a\":1234567,\"b\":1.5}")"},
            {"$formatNumber(1234.5, '#,##0.00')", "\"1,234.50\""},
            {"$formatNumber(1234.5, '0.0000e0')", "\"1.2345e3\""},
            {"$formatInteger(1234567, '#,##0')", "\"1,234,567\""},
            {"$formatInteger(1999, 'I')", "\"MCMXCIX\""},
            {"$formatInteger(5, 'W')", "\"FIVE\""},
            {"$parseInteger('mcmxcix', 'i')", "1999"},
            {"$parseInteger('FIVE', 'w')", "5"},
            {"$fromMillis(1521801216617)", "\"2018-03-23T10:33:36.617Z\""},
            {"$fromMillis(1521801216617, '[FN] [D] [MNn] [Y]')",
             "\"FRIDAY 23 March 2018\""},
            {"$toMillis('2018-03-23T10:33:36.617Z')", "1521801216617"},
            {"$toMillis('FRIDAY 23 APRIL 2021', '[FN] [D] [MN] [Y]')",
             "1619136000000"},
            {"$uppercase('title i')", "\"TITLE I\""},
            {"$lowercase('TITLE I')", "\"title i\""},
            {"$match('TITLE', /title/i).match", "\"TITLE\""},
            {"$encodeUrl('a,b\xc3\xa9')", "\"a%2Cb%C3%A9\""}};
        for (const auto& [text, expected] : cases) {
            Jsonata expr(text);
            EXPECT_EQ(expr.evaluate(nullptr).dump(), expected) << text;
        }
    }

private:
    std::locale locale_;
    std::string name_;
};

TEST_F(LocaleTest, classicLocale) { checkResults(); }

// Formats 1234.5 as 1.234,5
class CommaPunctuation : public std::numpunct<char> {
protected:
    char do_decimal_point() const override { return ','; }
    char do_thousands_sep() const override { return '.'; }
    std::string do_grouping() const override { return "\3"; }
};

TEST_F(LocaleTest, globalCppLocale) {
    std::locale::global(
        std::locale(std::locale::classic(), new CommaPunctuation));
    checkResults();
}

TEST_F(LocaleTest, germanCLocale) {
    if (!setCLocale({"de_DE.UTF-8", "de_DE.utf8", "de_DE", "de-DE"})) {
        GTEST_SKIP() << "no German locale";
    }
    checkResults();
}

TEST_F(LocaleTest, turkishCLocale) {
    if (!setCLocale({"tr_TR.UTF-8", "tr_TR.utf8", "tr_TR", "tr-TR"})) {
        GTEST_SKIP() << "no Turkish locale";
    }
    checkResults();
}

} // namespace jsonata
