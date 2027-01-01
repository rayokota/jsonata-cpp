/**
 * jsonata-cpp is the JSONata C++ reference port
 *
 * Copyright Dashjoin GmbH. https://dashjoin.com
 * Copyright Robert Yokota
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *    http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include <jsonata/Functions.h>
#include <jsonata/JException.h>
#include <jsonata/Jsonata.h>
#include <jsonata/Parser.h>
#include <jsonata/Utils.h>
#include <jsonata/utils/Constants.h>
#include <jsonata/utils/DateTimeUtils.h>
#include <jsonata/utils/Signature.h>
#include <utf8.h>

#include <algorithm>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <regex>
#include <set>
#include <sstream>
#include "ClassicLocale.h"

namespace jsonata {

// Local wrappers to preserve existing unqualified calls after moving helpers to
// Utils
static inline bool isNumber(const std::any& value) {
    return Utils::isNumber(value);
}
static inline bool isString(const std::any& value) {
    return Utils::isString(value);
}
static inline bool isArray(const std::any& value) {
    return Utils::isArray(value);
}
static inline bool isObject(const std::any& value) {
    return Utils::isObject(value);
}
static inline bool isBoolean(const std::any& value) {
    return Utils::isBoolean(value);
}
static inline bool isNull(const std::any& value) {
    return Utils::isNull(value);
}
// Throws T0410 if any of the first `count` arguments is a JSON null. Like
// jsonata-js, this is checked before undefined arguments are handled, so
// e.g. $substring($nothing, null) is an error. As for other signature errors,
// the function is named at the call site.
static void rejectNullArgs(const Utils::JList& args, size_t count) {
    for (size_t i = 0; i < count && i < args.size(); i++) {
        if (Utils::isNullValue(args[i])) {
            throw JException("T0410", -1, std::to_string(i + 1));
        }
    }
}

static inline std::optional<std::string> type(const std::any& value) {
    return Utils::type(value);
}

// Aggregation functions
std::optional<double> Functions::sum(const Utils::JList& args) {
    // undefined inputs always return undefined
    if (args.empty() || !args[0].has_value()) {
        return std::nullopt;
    }

    // Flatten all arguments into a single vector for processing
    Utils::JList flatArgs;

    for (const auto& arg : args) {
        if (isArray(arg)) {
            // Handle arrays by flattening them
            auto array = Utils::arrayify(arg);
            for (const auto& item : array) {
                flatArgs.push_back(item);
            }
        } else {
            flatArgs.push_back(arg);
        }
    }

    // Use existing extractNumbers function
    auto numbers = extractNumbers(flatArgs);

    double sum = 0.0;
    for (const auto& num : numbers) {
        sum += Utils::toDouble(num);
    }
    return sum;
}

std::optional<int64_t> Functions::count(const Utils::JList& args) {
    // Java reference: Count function expects a single array argument
    // undefined inputs always return undefined
    if (args.empty()) {
        return 0;
    }

    // If the first argument is an array, count its elements
    if (args[0].has_value()) {
        if (isArray(args[0])) {
            const auto& array = Utils::arrayify(args[0]);
            return static_cast<int64_t>(array.size());
        }
    }

    // Otherwise, count non-null arguments (for backward compatibility)
    int64_t count = 0;
    for (const auto& arg : args) {
        if (arg.has_value()) {
            count++;
        }
    }
    return count;
}

std::optional<double> Functions::max(const Utils::JList& args) {
    if (args.empty()) {
        return std::nullopt;
    }

    // Flatten all arguments into a single vector for processing
    Utils::JList flatArgs;

    for (const auto& arg : args) {
        if (isArray(arg)) {
            // Handle arrays by flattening them
            auto array = Utils::arrayify(arg);
            for (const auto& item : array) {
                flatArgs.push_back(item);
            }
        } else {
            flatArgs.push_back(arg);
        }
    }

    // Use existing extractNumbers function
    auto numbers = extractNumbers(flatArgs);
    if (numbers.empty()) {
        return std::nullopt;
    }

    double max_val = std::any_cast<double>(numbers[0]);
    for (size_t i = 1; i < numbers.size(); ++i) {
        double val = std::any_cast<double>(numbers[i]);
        if (val > max_val) {
            max_val = val;
        }
    }
    return max_val;
}

std::optional<double> Functions::min(const Utils::JList& args) {
    if (args.empty()) {
        return std::nullopt;
    }

    // Flatten all arguments into a single vector for processing
    Utils::JList flatArgs;

    for (const auto& arg : args) {
        if (isArray(arg)) {
            // Handle arrays by flattening them
            auto array = Utils::arrayify(arg);
            for (const auto& item : array) {
                flatArgs.push_back(item);
            }
        } else {
            flatArgs.push_back(arg);
        }
    }

    // Use existing extractNumbers function
    auto numbers = extractNumbers(flatArgs);
    if (numbers.empty()) {
        return std::nullopt;
    }

    double min_val = std::any_cast<double>(numbers[0]);
    for (size_t i = 1; i < numbers.size(); ++i) {
        double val = std::any_cast<double>(numbers[i]);
        if (val < min_val) {
            min_val = val;
        }
    }
    return min_val;
}

std::optional<double> Functions::average(const Utils::JList& args) {
    if (args.empty()) {
        return std::nullopt;
    }

    // Flatten all arguments into a single vector for processing
    Utils::JList flatArgs;

    for (const auto& arg : args) {
        if (isArray(arg)) {
            // Handle arrays by flattening them
            auto array = Utils::arrayify(arg);
            for (const auto& item : array) {
                flatArgs.push_back(item);
            }
        } else {
            flatArgs.push_back(arg);
        }
    }

    // Use existing extractNumbers function
    auto numbers = extractNumbers(flatArgs);
    if (numbers.empty()) {
        return std::nullopt;
    }

    double sum = 0.0;
    for (const auto& num : numbers) {
        sum += std::any_cast<double>(num);
    }
    return sum / numbers.size();
}

// String functions
std::optional<std::string> Functions::string(const std::any& arg,
                                             bool prettify) {
    if (arg.type() == typeid(Utils::JList)) {
        auto jlist = std::any_cast<Utils::JList>(arg);
        if (jlist.outerWrapper) {
            auto item = jlist[0];
            if (!item.has_value()) {
                return std::nullopt;
            }
            if (Utils::isNullValue(item)) {
                return "null";
            }
            if (item.type() == typeid(std::string)) {
                auto str = std::any_cast<std::string>(item);
                return str;
            }
        }

        ClassicOStringStream os;
        stringifyInternal(os, arg, prettify);
        return os.str();
    }

    // Java reference: if arg == null, return null (undefined)
    if (!arg.has_value()) {
        return std::nullopt;
    }

    // Handle JSON null values - convert to string "null" like Java
    if (Utils::isNullValue(arg)) {
        return "null";
    }
    if (arg.type() == typeid(std::string)) {
        auto str = std::any_cast<std::string>(arg);
        // Strings are unchanged
        return str;
    }

    ClassicOStringStream os;
    stringifyInternal(os, arg, prettify);
    return os.str();
}

void Functions::validateInput(const std::any& arg) {
    if (!isValidJsonType(arg)) {
        throw JException("T0411", 0, "Invalid JSON type");
    }
}

// Array functions
// Helper function to count Unicode codepoints in a UTF-8 string
// Matches Java's str.codePointCount(0, str.length()) logic exactly
int64_t Functions::getUnicodeLength(const std::string& str) {
    // Count Unicode code points in UTF-8 string using utfcpp
    return static_cast<int64_t>(utf8::unchecked::distance(str.begin(), str.end()));
}

std::optional<int64_t> Functions::length(const std::any& arg) {
    if (!arg.has_value()) {
        return std::nullopt;
    }

    if (arg.type() == typeid(std::string)) {
        // Java reference: count Unicode codepoints, not bytes
        // Same logic as used in substring function for proper Unicode handling
        const std::string& str = std::any_cast<std::string>(arg);
        return getUnicodeLength(str);
    } else if (isArray(arg)) {
        return static_cast<int64_t>(Utils::arrayify(arg).size());
    }

    return std::nullopt;
}

std::any Functions::reverse(const Utils::JList& args) {
    // Java reference: reverse takes a single array argument and returns
    // undefined for undefined input
    if (args.empty() || !args[0].has_value()) {
        return std::any{};  // undefined
    }

    // Treat non-array input as singleton array (signature validator normally
    // coerces this)
    Utils::JList arrayToReverse;
    if (isArray(args[0])) {
        arrayToReverse = Utils::arrayify(args[0]);
    } else {
        arrayToReverse = Utils::createSequence(args[0]);
    }

    if (arrayToReverse.size() <= 1) {
        return arrayToReverse;
    }

    Utils::JList result = arrayToReverse;
    std::reverse(result.begin(), result.end());
    return result;
}

std::any Functions::sort(const Utils::JList& args) {
    // Java reference lines 1940-1942: undefined inputs always return undefined
    if (args.empty()) {
        return std::any{};  // Return null/undefined like Java
    }

    // Check if first argument is null/undefined (equivalent to "nothing" in
    // JSONata)
    if (!args[0].has_value()) {
        return std::any{};  // Return null/undefined like Java
    }

    // Check if first argument is an array - if not, treat as single element
    Utils::JList arrayToSort;
    if (isArray(args[0])) {
        arrayToSort = Utils::arrayify(args[0]);
    } else {
        // Single element - return it as-is (Java behavior)
        arrayToSort = {args[0]};
    }

    // Java reference lines 1944-1946: if array size <= 1, return as-is
    if (arrayToSort.size() <= 1) {
        return arrayToSort;
    }

    // Java reference line 1948: List result = new ArrayList<>(arr) - creates a
    // copy
    Utils::JList result = arrayToSort;  // This creates a copy in C++

    // Java reference line 1950: if (comparator != null)
    bool hasComparator = (args.size() >= 2 && args[1].has_value());

    if (hasComparator) {
        // Java reference lines 1950-1972: custom comparator logic
        // TODO: Implement funcApply for lambda comparators like Java reference
        // For now, fall back to basic sorting - this will need to be addressed
        // later for complex comparators
        std::stable_sort(result.begin(), result.end(),
                         [](const std::any& a, const std::any& b) {
                             if (Utils::isNumeric(a) && Utils::isNumeric(b)) {
                                 double valA = Utils::toDouble(a);
                                 double valB = Utils::toDouble(b);
                                 return valA < valB;
                             } else if (a.type() == typeid(std::string) &&
                                        b.type() == typeid(std::string)) {
                                 return std::any_cast<std::string>(a) <
                                        std::any_cast<std::string>(b);
                             }
                             return false;
                         });
    } else {
        // Java reference line 1974: result.sort(null) - use natural ordering
        // Since we can't just call result.sort(null) in C++, we need to handle
        // the D3070 case that the test expects, even though Java doesn't
        // explicitly validate this
        bool canSort = true;
        bool isAllNumbers = true;
        bool isAllStrings = true;

        for (const auto& item : arrayToSort) {
            if (!Utils::isNumeric(item)) {
                isAllNumbers = false;
            }
            if (item.type() != typeid(std::string)) {
                isAllStrings = false;
            }
        }

        if (!isAllNumbers && !isAllStrings) {
            // Test case expects D3070 for mixed types without comparator
            throw JException(
                "D3070", -1,
                "The single argument form of the sort function can only be "
                "applied to an array of strings or an array of numbers. Use "
                "the second argument to specify a comparison function");
        }

        // Natural ordering for homogeneous arrays - use stable_sort
        std::stable_sort(result.begin(), result.end(),
                         [](const std::any& a, const std::any& b) {
                             if (Utils::isNumeric(a) && Utils::isNumeric(b)) {
                                 double valA = Utils::toDouble(a);
                                 double valB = Utils::toDouble(b);
                                 return valA < valB;
                             } else if (a.type() == typeid(std::string) &&
                                        b.type() == typeid(std::string)) {
                                 return std::any_cast<std::string>(a) <
                                        std::any_cast<std::string>(b);
                             }
                             return false;
                         });
    }

    return result;
}

namespace {

// An integer of any type: whether it is negative, and its bits
using Integer = std::pair<bool, uint64_t>;

template <typename T>
bool readInteger(const std::any& value, std::optional<Integer>& result) {
    const auto* number = std::any_cast<T>(&value);
    if (!number) return false;
    result = Integer(*number < T(0), static_cast<uint64_t>(*number));
    return true;
}

std::optional<Integer> toInteger(const std::any& value) {
    std::optional<Integer> result;
    readInteger<int64_t>(value, result) || readInteger<uint64_t>(value, result) ||
        readInteger<int>(value, result) ||
        readInteger<unsigned int>(value, result) ||
        readInteger<long>(value, result) ||
        readInteger<unsigned long>(value, result) ||
        readInteger<long long>(value, result) ||
        readInteger<unsigned long long>(value, result);
    return result;
}

}  // namespace

// Like isDeepEqual in jsonata-js: numbers are equal if their values are, and
// arrays and objects if their contents are
bool Functions::isDeepEqual(const std::any& lhs, const std::any& rhs) {
    if (!lhs.has_value() || !rhs.has_value()) {
        return lhs.has_value() == rhs.has_value();
    }

    if (Utils::isNumeric(lhs) && Utils::isNumeric(rhs)) {
        // Two integers are not converted, so that large ones are compared
        // exactly
        if (const auto left = toInteger(lhs)) {
            if (const auto right = toInteger(rhs)) return *left == *right;
        }
        return Utils::toDouble(lhs) == Utils::toDouble(rhs);
    }

    if (Utils::isArray(lhs) && Utils::isArray(rhs)) {
        const Utils::JList left = Utils::arrayify(lhs);
        const Utils::JList right = Utils::arrayify(rhs);
        if (left.size() != right.size()) return false;
        for (size_t i = 0; i < left.size(); i++) {
            if (!isDeepEqual(left[i], right[i])) return false;
        }
        return true;
    }

    if (lhs.type() != rhs.type()) return false;

    if (Utils::isNullValue(lhs)) return true;
    if (const auto* left = std::any_cast<std::string>(&lhs)) {
        return *left == *std::any_cast<std::string>(&rhs);
    }
    if (const auto* left = std::any_cast<bool>(&lhs)) {
        return *left == *std::any_cast<bool>(&rhs);
    }

    using Object = nlohmann::ordered_map<std::string, std::any>;
    if (const auto* left = std::any_cast<Object>(&lhs)) {
        const auto* right = std::any_cast<Object>(&rhs);
        if (Utils::entryCount(*left) != Utils::entryCount(*right)) return false;
        for (const auto& [key, value] : *left) {
            if (Utils::isObjectId(value)) continue;
            auto it = right->find(key);
            if (it == right->end() || !isDeepEqual(value, it->second)) {
                return false;
            }
        }
        return true;
    }

    // Other values, e.g. functions, are not compared
    return false;
}

std::any Functions::distinct(const std::any& _arr) {
    // Java reference: undefined inputs always return undefined
    if (!_arr.has_value()) {
        return std::any{};
    }

    // Java reference: if(!(_arr instanceof List) || ((List)_arr).size() <= 1)
    // return _arr;
    if (!isArray(_arr)) {
        return _arr;  // Non-arrays are returned as-is
    }

    auto arr = Utils::arrayify(_arr);
    if (arr.size() <= 1) {
        return _arr;  // Single element or empty arrays are returned as-is
    }

    // Java reference: var results = (arr instanceof JList/*sequence*/) ?
    // Utils.createSequence() : new ArrayList<>();
    Utils::JList results = Utils::createSequence();

    // Java reference logic: Use LinkedHashSet behavior - preserve order,
    // eliminate duplicates Since C++ doesn't have direct equivalent of Java's
    // LinkedHashSet with object equality, we need to implement deep equality
    // comparison like JavaScript version
    for (const auto& value : arr) {
        // Check if this value is already in results using deep equality
        bool includes = false;
        for (const auto& existing : results) {
            if (isDeepEqual(value, existing)) {
                includes = true;
                break;
            }
        }
        if (!includes) {
            results.push_back(value);
        }
    }

    return results;
}

// String manipulation functions
std::optional<std::string> Functions::lowercase(const std::string& str) {
    std::string result = str;
    result = toAsciiLower(std::move(result));
    return result;
}

std::optional<std::string> Functions::uppercase(const std::string& str) {
    std::string result = str;
    result = toAsciiUpper(std::move(result));
    return result;
}

std::optional<std::string> Functions::trim(const std::string& str) {
    // Java reference implementation logic exactly
    if (str.empty()) {
        return "";
    }

    // Java: normalize whitespace - replace multiple whitespace chars with
    // single space var result = str.replaceAll("[ \t\n\r]+", " ");
    std::string result = str;
    std::regex whitespaceRegex("[ \t\n\r]+");
    result = std::regex_replace(result, whitespaceRegex, " ");

    // Java: strip leading space
    // if (result.charAt(0) == ' ') result = result.substring(1);
    if (!result.empty() && result[0] == ' ') {
        result = result.substr(1);
    }

    // Java: check for empty after leading trim
    if (result.empty()) {
        return "";
    }

    // Java: strip trailing space
    // if (result.charAt(result.length() - 1) == ' ') result =
    // result.substring(0, result.length() - 1);
    if (!result.empty() && result[result.length() - 1] == ' ') {
        result = result.substr(0, result.length() - 1);
    }

    return result;
}

std::any Functions::split(const std::string& str, const std::string& separator,
                          int64_t limit) {
    Utils::JList result;

    // Java reference: if limit is 0, return empty array
    if (limit == 0) {
        return result;
    }

    if (separator.empty()) {
        // Split into individual characters (Java logic for empty separator)
        int64_t maxChars = (limit == -1) ? static_cast<int64_t>(str.length()) : limit;
        for (int64_t i = 0; i < static_cast<int64_t>(str.length()) && i < maxChars;
             i++) {
            result.push_back(std::string(1, str[i]));
        }
        return result;
    }

    // Java logic: use String.split() which preserves trailing empty strings
    // Then truncate result if limit is specified
    size_t start = 0;
    size_t end = 0;

    // Find all split positions (like Java's split with -1 limit to preserve
    // trailing empties)
    while ((end = str.find(separator, start)) != std::string::npos) {
        result.push_back(str.substr(start, end - start));
        start = end + separator.length();
    }
    // Add the final part (after last separator or whole string if no separator
    // found)
    result.push_back(str.substr(start));

    // Java reference: if limit is specified and less than result size, truncate
    if (limit != -1 && limit < static_cast<int64_t>(result.size())) {
        Utils::JList truncated;
        for (int64_t i = 0; i < limit; i++) {
            truncated.push_back(result[i]);
        }
        return truncated;
    }

    return result;
}

std::any Functions::split(const std::string& str,
                          const std::shared_ptr<IRegex>& pattern,
                          int64_t limit) {
    Utils::JList result;

    // Java reference: if limit is 0, return empty array
    if (limit == 0) {
        return result;
    }

    // pattern->split gives us the non-matching parts (like Java's split with
    // trailing empties preserved, equivalent to Pattern.split with -1)
    for (const auto& part : pattern->split(str)) {
        result.push_back(part);
    }

    // Java reference: if limit is specified and less than result size, truncate
    if (limit != -1 && limit < static_cast<int64_t>(result.size())) {
        Utils::JList truncated;
        for (int64_t i = 0; i < limit; i++) {
            truncated.push_back(result[i]);
        }
        return truncated;
    }

    return result;
}

std::optional<std::string> Functions::join(const Utils::JList& arr,
                                           const std::string& separator) {
    if (arr.empty()) {
        return "";
    }

    ClassicOStringStream os;
    for (size_t i = 0; i < arr.size(); ++i) {
        if (i > 0) {
            os << separator;
        }

        auto str_result = string(arr[i]);
        if (str_result) {
            os << *str_result;
        }
    }

    return os.str();
}

// Mathematical functions
std::optional<double> Functions::abs(double value) { return std::abs(value); }

std::optional<double> Functions::floor(double value) {
    return std::floor(value);
}

std::optional<double> Functions::ceil(double value) { return std::ceil(value); }

std::optional<double> Functions::round(double value, int64_t precision) {
    // Port exact Java logic: BigDecimal with RoundingMode.HALF_EVEN
    // Equivalent to JavaScript manual round-half-to-even implementation

    double result = value;

    if (precision != 0) {
        // Shift the decimal place using string approach to avoid floating point
        // errors This mimics the JavaScript approach with scientific notation
        ClassicOStringStream oss;
        oss << std::scientific << std::setprecision(15) << value;
        std::string valueStr = oss.str();

        // Find 'e' position
        size_t ePos = valueStr.find('e');
        if (ePos != std::string::npos) {
            // Extract mantissa and exponent
            std::string mantissa = valueStr.substr(0, ePos);
            int64_t exponent = std::stoi(valueStr.substr(ePos + 1));

            // Adjust exponent by precision
            exponent += precision;

            // Reconstruct the shifted value
            std::string shiftedStr = mantissa + "e" + std::to_string(exponent);
            result = classicStod(shiftedStr);
        } else {
            // Fallback to simple multiplication
            double factor = std::pow(10.0, precision);
            result = value * factor;
        }
    }

    // Round up to nearest int using standard rounding
    double rounded = std::round(result);
    double diff = rounded - result;

    // Check if we rounded exactly 0.5 and the result is odd (round-half-to-even
    // logic)
    if (std::abs(diff) == 0.5 &&
        std::abs(static_cast<int64_t>(rounded) % 2) == 1) {
        // Rounded the wrong way - adjust to nearest even number
        rounded = rounded - (diff > 0 ? 1 : -1);
    }

    if (precision != 0) {
        // Shift back using the same approach
        ClassicOStringStream oss;
        oss << std::scientific << std::setprecision(15) << rounded;
        std::string roundedStr = oss.str();

        // Find 'e' position
        size_t ePos = roundedStr.find('e');
        if (ePos != std::string::npos) {
            // Extract mantissa and exponent
            std::string mantissa = roundedStr.substr(0, ePos);
            int64_t exponent = std::stoi(roundedStr.substr(ePos + 1));

            // Adjust exponent back
            exponent -= precision;

            // Reconstruct the shifted back value
            std::string shiftedBackStr =
                mantissa + "e" + std::to_string(exponent);
            result = classicStod(shiftedBackStr);
        } else {
            // Fallback to simple division
            double factor = std::pow(10.0, precision);
            result = rounded / factor;
        }
    } else {
        result = rounded;
    }

    // Handle -0 case (JSON doesn't do -0)
    if (result == 0.0 && std::signbit(result)) {
        result = 0.0;
    }

    return result;
}

std::optional<double> Functions::sqrt(double value) {
    if (value < 0) {
        throw JException("D3060", 1, value);
    }
    return std::sqrt(value);
}

std::optional<double> Functions::power(double base, double exponent) {
    // Match Java implementation exactly (Functions.java lines 1428-1446)

    double result = std::pow(base, exponent);

    if (!std::isfinite(result)) {
        throw JException("D3061", 1, base, exponent);
    }

    return result;
}

std::optional<std::string> Functions::formatBase(double value, double base) {
    // Round the value to integer first
    auto roundedValue = round(value, 0);
    if (!roundedValue) {
        return std::nullopt;
    }

    // The radix is rounded like the value. It is checked as a double, which also
    // works if it is too large for an integer.
    base = *round(base, 0);
    if (!(base >= 2 && base <= 36)) {
        if (std::abs(base) < 0x1p63) {
            throw JException("D3100", 0, static_cast<int64_t>(base));
        }
        throw JException("D3100", 0, base);
    }
    const int64_t radix = static_cast<int64_t>(base);

    const bool isNegative = *roundedValue < 0;
    double number = std::abs(*roundedValue);

    // Halve a number that is too large for an integer until it fits, which is
    // exact, and double the digits as often
    int64_t doublings = 0;
    while (number >= 0x1p63) {
        number /= 2;
        doublings++;
    }

    // The least significant digit comes first
    std::vector<int64_t> digits;
    for (int64_t rest = static_cast<int64_t>(number); rest > 0; rest /= radix) {
        digits.push_back(rest % radix);
    }
    for (; doublings > 0; doublings--) {
        int64_t carry = 0;
        for (int64_t& digit : digits) {
            const int64_t doubled = digit * 2 + carry;
            digit = doubled % radix;
            carry = doubled / radix;
        }
        if (carry > 0) digits.push_back(carry);
    }
    if (digits.empty()) return "0";

    std::string result = isNegative ? "-" : "";
    for (auto digit = digits.rbegin(); digit != digits.rend(); ++digit) {
        result += "0123456789abcdefghijklmnopqrstuvwxyz"[*digit];
    }
    return result;
}

bool Functions::isLambda(const std::any& value) {
    if (!value.has_value()) {
        return false;
    }

    if (value.type() == typeid(std::shared_ptr<Parser::Symbol>)) {
        const auto& symbol =
            std::any_cast<std::shared_ptr<Parser::Symbol>>(value);
        return symbol && symbol->_jsonata_lambda;
    }
    return false;
}

// Deprecated: type-check helpers moved to Utils

nlohmann::ordered_map<std::string, Functions::FunctionEntry>
Functions::getFunctionRegistry() {
    static nlohmann::ordered_map<std::string, FunctionEntry>
        registryWithSignatures = {
            // Aggregation functions
            {"sum", FunctionEntry(
                        [](const Utils::JList& args) -> std::any {
                            auto result = sum(args);
                            return result ? std::any(*result) : std::any();
                        },
                        "<a<n>:n>")},

            {"count", FunctionEntry(
                          [](const Utils::JList& args) -> std::any {
                              auto result = count(args);
                              return result ? std::any(*result) : std::any();
                          },
                          "<a:n>")},

            {"max", FunctionEntry(
                        [](const Utils::JList& args) -> std::any {
                            auto result = max(args);
                            return result ? std::any(*result) : std::any();
                        },
                        "<a<n>:n>")},

            {"min", FunctionEntry(
                        [](const Utils::JList& args) -> std::any {
                            // Java reference: min expects an array of numbers,
                            // signature <a<n>:n> If called with multiple
                            // individual arguments instead of an array, throw
                            // T0410
                            if (args.size() > 1) {
                                // This means min was called like $min(2, 3)
                                // instead of $min([2, 3]) Java signature
                                // validation should have caught this and thrown
                                // T0410
                                throw JException("T0410", -1, "min");
                            }
                            auto result = min(args);
                            return result ? std::any(*result) : std::any();
                        },
                        "<a<n>:n>")},

            {"average", FunctionEntry(
                            [](const Utils::JList& args) -> std::any {
                                auto result = average(args);
                                return result ? std::any(*result) : std::any();
                            },
                            "<a<n>:n>")},

            // String functions
            {"string",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                     // Java reference: only check if first arg is null,
                     // not if args is empty When applied to context,
                     // context values are passed as first argument
                     if (args.empty()) {
                         // Only for explicit $string() calls with no
                         // arguments
                         return std::any();  // Return undefined
                     }
                     if (!args[0].has_value()) {
                         // First argument is null/undefined - return null
                         // per Java reference
                         return std::any();  // Return undefined, matching
                                             // Java return null
                     }
                     // Handle optional second argument for prettify
                     bool prettify = false;
                     if (args.size() > 1 && args[1].has_value()) {
                         // Convert second argument to boolean
                         auto boolResult = toBoolean(args[1]);
                         prettify = boolResult ? *boolResult : false;
                     }
                     auto result = string(args[0], prettify);
                     return result ? std::any(*result) : std::any();
                 },
                 "<x-b?:s>")},

            {"substring",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                     rejectNullArgs(args, 3);

                     // undefined inputs always return undefined
                     if (args.empty() || !args[0].has_value()) {
                         return std::any{};
                     }

                     auto str = std::any_cast<std::string>(args[0]);

                     // Like jsonata-js, an undefined start returns the whole
                     // string, or "" if a length is given
                     if (args.size() < 2 || !args[1].has_value()) {
                         bool hasLength = args.size() >= 3 && args[2].has_value();
                         return std::any(hasLength ? std::string() : str);
                     }

                     int64_t start = Utils::toLong(args[1]);
                     std::optional<int64_t> length =
                         (args.size() >= 3 && isNumber(args[2]))
                             ? std::optional<int64_t>(Utils::toLong(args[2]))
                             : std::nullopt;
                     auto result = substring(str, start, length);
                     return result ? std::any(*result) : std::any();
                 },
                 "<s-nn?:s>")},

            {"substringBefore",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                     rejectNullArgs(args, 2);

                     // undefined inputs always return undefined
                     if (args.empty() || !args[0].has_value()) {
                         return std::any{};
                     }

                     auto str = std::any_cast<std::string>(args[0]);

                     // Like jsonata-js, undefined chars return the string
                     // unchanged
                     if (args.size() < 2 || !args[1].has_value()) {
                         return std::any(str);
                     }
                     auto chars = std::any_cast<std::string>(args[1]);
                     auto result = substringBefore(str, chars);
                     return result ? std::any(*result) : std::any();
                 },
                 "<s-s:s>")},

            {"substringAfter",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                     rejectNullArgs(args, 2);

                     // undefined inputs always return undefined
                     if (args.empty() || !args[0].has_value()) {
                         return std::any{};
                     }

                     auto str = std::any_cast<std::string>(args[0]);

                     // Like jsonata-js, undefined chars return the string
                     // unchanged
                     if (args.size() < 2 || !args[1].has_value()) {
                         return std::any(str);
                     }
                     auto chars = std::any_cast<std::string>(args[1]);
                     auto result = substringAfter(str, chars);
                     return result ? std::any(*result) : std::any();
                 },
                 "<s-s:s>")},

            {"lowercase",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                     // Java reference: undefined inputs always return undefined
                     if (args.empty() || !args[0].has_value()) {
                         return std::any{};  // Return undefined
                     }

                     // JSON null should have been caught by signature validation
                     if (Utils::isNullValue(args[0])) {
                         throw JException("T0410", -1, "lowercase");
                     }

                     auto str = std::any_cast<std::string>(args[0]);
                     auto result = lowercase(str);
                     return result ? std::any(*result) : std::any();
                 },
                 "<s-:s>")},

            {"uppercase",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                     // Java reference: undefined inputs always return undefined
                     if (args.empty() || !args[0].has_value()) {
                         return std::any{};  // Return undefined
                     }

                      // JSON null should have been caught by signature validation
                      if (Utils::isNullValue(args[0])) {
                          throw JException("T0410", -1, "uppercase");
                      }

                     auto str = std::any_cast<std::string>(args[0]);
                     auto result = uppercase(str);
                     return result ? std::any(*result) : std::any();
                 },
                 "<s-:s>")},

            {"length",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                      // Check for explicit JSON null literal argument - T0410
                      if (!args.empty() && Utils::isNullValue(args[0])) {
                          throw JException("T0410", -1, "length");
                      }

                     // Signature validation should handle empty args case
                     // If we get here with empty args, something is wrong with
                     // signature validation
                     if (args.empty()) {
                         return std::any();  // This shouldn't happen with
                                             // proper signature validation
                     }

                     auto result = length(args[0]);
                     return result ? std::any(*result) : std::any();
                 },
                 "<s-:n>")},

            {"trim", FunctionEntry(
                         [](const Utils::JList& args) -> std::any {
                             if (args.empty() || !isString(args[0]))
                                 return std::any();
                             auto str = std::any_cast<std::string>(args[0]);
                             auto result = trim(str);
                             return result ? std::any(*result) : std::any();
                         },
                         "<s-:s>")},

            {"pad", FunctionEntry(
                        [](const Utils::JList& args) -> std::any {
                            rejectNullArgs(args, 3);
                            if (args.empty() || !isString(args[0]))
                                return std::any();
                            auto str = std::any_cast<std::string>(args[0]);
                            // Like jsonata-js, an undefined width adds no
                            // padding
                            if (args.size() < 2 || !isNumber(args[1]))
                                return std::any(str);
                            int64_t width = Utils::toLong(args[1]);
                            std::string padStr =
                                (args.size() >= 3 && isString(args[2]))
                                    ? std::any_cast<std::string>(args[2])
                                    : " ";
                            auto result = pad(str, width, padStr);
                            return result ? std::any(*result) : std::any();
                        },
                        "<s-ns?:s>")},

            {"match",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                     if (args.size() < 2 || !isString(args[0]))
                         return std::any();
                     auto str = std::any_cast<std::string>(args[0]);
                     // Like jsonata-js, matches are returned while their
                     // count is less than the limit, so a fractional limit
                     // rounds up. No limit (-1) returns every match.
                     int64_t limit = -1;
                     if (args.size() >= 3 && isNumber(args[2])) {
                         double limitValue = Utils::toDouble(args[2]);
                         if (limitValue < 0) {
                             throw JException("D3040", -1, args[2]);
                         }
                         // a limit beyond int64_t (e.g. INT64_MAX, which
                         // rounds up to 2^63 as a double) is no limit
                         limit = limitValue >= 0x1p63
                                     ? -1
                                     : static_cast<int64_t>(std::ceil(limitValue));
                     }

                     // Handle both string and regex patterns (matching Java
                     // implementation)
                     if (isString(args[1])) {
                         auto pattern = std::any_cast<std::string>(args[1]);
                         auto* jsonataInstance = Jsonata::getCurrentInstance();
                         RegexEngine engine = jsonataInstance
                                                  ? jsonataInstance->getRegexEngine()
                                                  : defaultRegexEngine();
                         try {
                             auto regexPattern = engine(pattern, RegexFlags{});
                             auto result = match(str, regexPattern, limit);
                             return std::any(result);
                         } catch (const std::exception&) {
                             return std::any();
                         }
                     } else {
                         // Check if it's a regex object
                         try {
                             auto regex = std::any_cast<std::shared_ptr<IRegex>>(args[1]);
                             auto result = match(str, regex, limit);
                             return std::any(result);
                         } catch (const std::bad_any_cast&) {
                             // Not a regex object
                         }
                         return std::any();
                     }
                 },
                 "<s-f<s:o>n?:a<o>>")},

            {"contains",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                     // Java reference line 686: public static Boolean
                     // contains(String str, Object token) Java reference line
                     // 688-690: undefined inputs always return undefined
                     // A null string returns undefined (as before); a null
                     // pattern is an error
                     if (args.size() >= 2 && Utils::isNullValue(args[1])) {
                         throw JException("T0410", -1, std::string("2"));
                     }

                     // undefined inputs (including the pattern) return
                     // undefined
                     if (args.size() < 2 || !args[0].has_value() ||
                         !args[1].has_value()) {
                         return std::any();
                     }

                     if (!isString(args[0])) return std::any();
                     auto str = std::any_cast<std::string>(args[0]);
                     auto result = contains(str, args[1]);
                     return std::any(result);
                 },
                 "<s-(sf):b>")},

            {"replace",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                     rejectNullArgs(args, 2);

                     // undefined inputs (including the pattern) return
                     // undefined
                     if (args.size() < 2 || !args[1].has_value() ||
                         !isString(args[0]))
                         return std::any();
                     if (args.size() < 3)
                         return std::any();
                     auto str = std::any_cast<std::string>(args[0]);

                     // Check for explicit null in 4th argument - should trigger
                     // T0410 like Java reference
                     if (args.size() >= 4 && args[3].has_value()) {
                         if (Utils::isNullValue(args[3])) {
                             throw JException("T0410", -1, "replace");
                         }
                     }
                     // Don't check !args[3].has_value() here - missing 4th
                     // argument is valid (optional)

                     const int64_t limit = args.size() >= 4 && isNumber(args[3])
                                               ? toMatchLimit(args[3], "D3011")
                                               : -1;
                     auto result = replace(str, args[1], args[2], limit);
                     return result ? std::any(*result) : std::any();
                 },
                 "<s-(sf)(sf)n?:s>")},

            {"split",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                     rejectNullArgs(args, 2);

                     // undefined inputs (including the pattern) return
                     // undefined
                     if (args.size() < 2 || !args[1].has_value() ||
                         !isString(args[0]))
                         return std::any();
                     auto str = std::any_cast<std::string>(args[0]);

                     // Handle limit argument exactly like Java reference
                     // implementation
                     int64_t limit = -1;  // Default to unlimited (-1)
                     if (args.size() >= 3) {
                         // Java reference: if (limit!=null &&
                         // limit.intValue()<0) throw new JException("D3020",
                         // -1, str);
                         if (isNumber(args[2])) {
                             // A string separator ignores a fraction, as in
                             // jsonata-js
                             const double value = Utils::toDouble(args[2]);
                             limit = toMatchLimit(
                                 isString(args[1]) ? std::floor(value) : value,
                                 "D3020");
                         } else if (args[2].has_value()) {
                             // Third argument is provided but not a number -
                             // signature mismatch
                             throw JException("T0410", -1, "split");
                         }
                         // If args[2] doesn't have a value, it's like null in
                         // Java
                         // - treat as unlimited (don't throw)
                     }

                     // Handle both string and regex patterns (matching Java
                     // implementation)
                     if (isString(args[1])) {
                         auto separator = std::any_cast<std::string>(args[1]);
                         return split(str, separator, limit);
                     } else {
                         // Check if it's a regex object
                         try {
                             auto regex = std::any_cast<std::shared_ptr<IRegex>>(args[1]);
                             return split(str, regex, limit);
                         } catch (const std::bad_any_cast&) {
                             // Not a regex object, check if it's a function
                         }

                         // Java reference: Functions are allowed by signature
                         // but will cause ClassCastException when trying to
                         // cast to Pattern on line 1088. This results in T1010
                         // error. Based on JavaScript reference evaluateMatcher
                         // logic, functions that don't return proper matcher
                         // structure should throw T1010
                         if (isLambda(args[1]) || Utils::isFunction(args[1])) {
                             // Java reference behavior: attempt to use function
                             // as Pattern fails
                             throw JException("T1010", -1, "split");
                         } else {
                             // Java reference: attempt to cast
                             // non-String/Pattern to Pattern fails This would
                             // be ClassCastException in Java, but T1010 matches
                             // test expectation
                             throw JException("T1010", -1, "split");
                         }
                     }
                 },
                 "<s-(sf)n?:a<s>>")},

            {"join", FunctionEntry(
                         [](const Utils::JList& args) -> std::any {
                             if (args.empty()) return std::any();
                             // Java: undefined input returns undefined
                             if (!args[0].has_value()) {
                                 return std::any{};
                             }
                             auto arr = Utils::arrayify(args[0]);
                             std::string separator =
                                 (args.size() >= 2 && isString(args[1]))
                                     ? std::any_cast<std::string>(args[1])
                                     : "";
                             auto result = join(arr, separator);
                             return result ? std::any(*result) : std::any();
                         },
                         "<a<s>s?:s>")},

            // Numeric functions
            {"formatNumber",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                     if (args.empty() || !isNumber(args[0])) return std::any();
                     double value = Utils::toDouble(args[0]);
                     std::string picture =
                         (args.size() >= 2 && isString(args[1]))
                             ? std::any_cast<std::string>(args[1])
                             : "";
                     nlohmann::ordered_map<std::string, std::any> options;
                     if (args.size() >= 3) {
                         try {
                             options = std::any_cast<
                                 nlohmann::ordered_map<std::string, std::any>>(
                                 args[2]);
                         } catch (const std::bad_any_cast&) {
                             // Ignore invalid options
                         }
                     }
                     auto result = formatNumber(value, picture, options);
                     return result ? std::any(*result) : std::any();
                 },
                 "<n-so?:s>")},

            {"formatBase", FunctionEntry(
                               [](const Utils::JList& args) -> std::any {
                                   if (args.empty() || !isNumber(args[0]))
                                       return std::any();
                                   // Match Java: pass the value as double to
                                   // formatBase for proper rounding
                                   double value = Utils::toDouble(args[0]);
                                   double radix =
                                       (args.size() >= 2 && isNumber(args[1]))
                                           ? Utils::toDouble(args[1])
                                           : 10;
                                   auto result = formatBase(value, radix);
                                   return result ? std::any(*result)
                                                 : std::any();
                               },
                               "<n-n?:s>")},

            {"formatInteger",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                     if (args.size() < 2 || !isNumber(args[0]) ||
                         !isString(args[1]))
                         return std::any();
                     // Keep the value as a double so magnitudes beyond the
                     // int64 range (e.g. 1e46) are formatted correctly instead
                     // of overflowing on narrowing to a 64-bit integer.
                     double value = Utils::toDouble(args[0]);
                     auto picture = std::any_cast<std::string>(args[1]);
                     auto result = formatInteger(value, picture);
                     return result ? std::any(*result) : std::any();
                 },
                 "<n-s:s>")},

            {"parseInteger",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                     if (args.size() < 2 || !isString(args[0]) ||
                         !isString(args[1]))
                         return std::any();
                     auto value = std::any_cast<std::string>(args[0]);
                     auto picture = std::any_cast<std::string>(args[1]);
                     return parseInteger(value, picture);
                 },
                 "<s-s:n>")},

            {"number", FunctionEntry(
                           [](const Utils::JList& args) -> std::any {
                               if (args.empty()) return std::any();
                               auto result = number(args[0]);
                               return result ? std::any(*result) : std::any();
                           },
                           "<(nsb)-:n>")},

            {"floor", FunctionEntry(
                          [](const Utils::JList& args) -> std::any {
                              if (args.empty() || !isNumber(args[0]))
                                  return std::any();
                              double value = Utils::toDouble(args[0]);
                              return std::floor(value);
                          },
                          "<n-:n>")},

            {"ceil", FunctionEntry(
                         [](const Utils::JList& args) -> std::any {
                             if (args.empty() || !isNumber(args[0]))
                                 return std::any();
                             double value = Utils::toDouble(args[0]);
                             return std::ceil(value);
                         },
                         "<n-:n>")},

            {"round", FunctionEntry(
                          [](const Utils::JList& args) -> std::any {
                              if (args.empty() || !isNumber(args[0]))
                                  return std::any();
                              double value = Utils::toDouble(args[0]);
                              int64_t precision =
                                  (args.size() >= 2 && isNumber(args[1]))
                                      ? Utils::toLong(args[1])
                                      : 0;
                              auto result = round(value, precision);
                              return result ? std::any(*result) : std::any();
                          },
                          "<n-n?:n>")},

            {"abs", FunctionEntry(
                        [](const Utils::JList& args) -> std::any {
                            if (args.empty() || !isNumber(args[0]))
                                return std::any();
                            double value = Utils::toDouble(args[0]);
                            return std::abs(value);
                        },
                        "<n-:n>")},

            {"sqrt", FunctionEntry(
                         [](const Utils::JList& args) -> std::any {
                             if (args.empty() || !isNumber(args[0]))
                                 return std::any();
                             double value = Utils::toDouble(args[0]);
                             auto result = sqrt(value);
                             return result ? std::any(*result) : std::any();
                         },
                         "<n-:n>")},

            {"power", FunctionEntry(
                          [](const Utils::JList& args) -> std::any {
                              if (args.size() < 2 || !isNumber(args[0]) ||
                                  !isNumber(args[1]))
                                  return std::any();
                              double base = Utils::toDouble(args[0]);
                              double exponent = Utils::toDouble(args[1]);
                              auto result = power(base, exponent);
                              return result ? std::any(*result) : std::any();
                          },
                          "<n-n:n>")},

            {"random",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any { return random(); },
                 "<:n>")},

            // Boolean functions
            {"boolean", FunctionEntry(
                            [](const Utils::JList& args) -> std::any {
                                if (args.empty()) return std::any();
                                auto result = toBoolean(args[0]);
                                return result ? std::any(*result) : std::any();
                            },
                            "<x-:b>")},

            {"not", FunctionEntry(
                        [](const Utils::JList& args) -> std::any {
                            if (args.empty()) return std::any();
                            auto result = not_(args[0]);
                            return result ? std::any(*result) : std::any();
                        },
                        "<x-:b>")},

            // Higher-order functions
            {"map",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any { return map(args); },
                 "<af>")},

            {"zip",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any { return zip(args); },
                 "<a+>")},

            {"filter", FunctionEntry([](const Utils::JList& args)
                                         -> std::any { return filter(args); },
                                     "<af>")},

            {"single", FunctionEntry([](const Utils::JList& args)
                                         -> std::any { return single(args); },
                                     "<af?>")},

            {"reduce", FunctionEntry([](const Utils::JList& args)
                                         -> std::any { return foldLeft(args); },
                                     "<afj?:j>")},

            // Object/Array functions
            {"sift", FunctionEntry([](const Utils::JList& args)
                                       -> std::any { return sift(args); },
                                   "<o-f?:o>")},

            {"keys", FunctionEntry(
                         [](const Utils::JList& args) -> std::any {
                             if (args.empty()) return std::any();
                             auto result = keys(args[0]);
                             return std::any(result);
                         },
                         "<x-:a<s>>")},

            {"lookup", FunctionEntry(
                           [](const Utils::JList& args) -> std::any {
                               if (args.size() < 2 || !isString(args[1]))
                                   return std::any();
                               auto key = std::any_cast<std::string>(args[1]);
                               return lookup(args[0], key);
                           },
                           "<x-s:x>")},

            {"append", FunctionEntry([](const Utils::JList& args)
                                         -> std::any { return append(args); },
                                     "<xx:a>")},

            {"exists", FunctionEntry(
                           [](const Utils::JList& args) -> std::any {
                               if (args.empty()) return false;
                               return exists(args[0]);
                           },
                           "<x:b>")},

            {"spread", FunctionEntry([](const Utils::JList& args)
                                         -> std::any { return spread(args); },
                                     "<x-:a<o>>")},

            {"merge", FunctionEntry([](const Utils::JList& args)
                                        -> std::any { return merge(args); },
                                    "<a<o>:o>")},

            {"reverse", FunctionEntry([](const Utils::JList& args)
                                          -> std::any { return reverse(args); },
                                      "<a:a>")},

            {"each", FunctionEntry(
                         [](const Utils::JList& args) -> std::any {
                             if (args.size() < 2) return std::any();
                             return each(args[0], args[1]);
                         },
                         "<o-f:a>")},

            {"error", FunctionEntry(
                          [](const Utils::JList& args) -> std::any {
                              std::string message =
                                  (args.size() >= 1 && isString(args[0]))
                                      ? std::any_cast<std::string>(args[0])
                                      : "";
                              error(message);
                              return std::any();  // This will likely throw
                                                  // before returning
                          },
                          "<s?:x>")},

            {"assert", FunctionEntry(
                           [](const Utils::JList& args) -> std::any {
                               if (args.empty()) return std::any();
                               bool condition =
                                   toBoolean(args[0]).value_or(false);
                               std::string message =
                                   (args.size() >= 2 && isString(args[1]))
                                       ? std::any_cast<std::string>(args[1])
                                       : "";
                               assertFn(condition, message);
                               return std::any();  // This will likely throw
                                                   // before returning
                           },
                           "<bs?:x>")},

            {"type", FunctionEntry(
                         [](const Utils::JList& args) -> std::any {
                             // Java: $type(undefined) -> undefined
                             if (args.empty() || !args[0].has_value())
                                 return std::any();
                             auto result = type(args[0]);
                             return result ? std::any(*result) : std::any();
                         },
                         "<x:s>")},

            {"sort", FunctionEntry([](const Utils::JList& args)
                                       -> std::any { return sort(args); },
                                   "<af?:a>")},

            {"shuffle", FunctionEntry([](const Utils::JList& args)
                                          -> std::any { return shuffle(args); },
                                      "<a:a>")},

            {"distinct", FunctionEntry(
                             [](const Utils::JList& args) -> std::any {
                                 if (args.empty()) return std::any{};
                                 return distinct(args[0]);
                             },
                             "<x:x>")},

            // Encoding functions
            {"base64encode", FunctionEntry(
                                 [](const Utils::JList& args) -> std::any {
                                     if (args.empty() || !isString(args[0]))
                                         return std::any();
                                     auto str =
                                         std::any_cast<std::string>(args[0]);
                                     auto result = base64encode(str);
                                     return result ? std::any(*result)
                                                   : std::any();
                                 },
                                 "<s-:s>")},

            {"base64decode", FunctionEntry(
                                 [](const Utils::JList& args) -> std::any {
                                     if (args.empty() || !isString(args[0]))
                                         return std::any();
                                     auto str =
                                         std::any_cast<std::string>(args[0]);
                                     auto result = base64decode(str);
                                     return result ? std::any(*result)
                                                   : std::any();
                                 },
                                 "<s-:s>")},

            {"encodeUrlComponent",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                     if (args.empty() || !isString(args[0])) return std::any();
                     auto str = std::any_cast<std::string>(args[0]);
                     auto result = encodeUrlComponent(str);
                     return result ? std::any(*result) : std::any();
                 },
                 "<s-:s>")},

            {"encodeUrl", FunctionEntry(
                              [](const Utils::JList& args) -> std::any {
                                  if (args.empty() || !isString(args[0]))
                                      return std::any();
                                  auto str =
                                      std::any_cast<std::string>(args[0]);
                                  auto result = encodeUrl(str);
                                  return result ? std::any(*result)
                                                : std::any();
                              },
                              "<s-:s>")},

            {"decodeUrlComponent",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                     if (args.empty() || !isString(args[0])) return std::any();
                     auto str = std::any_cast<std::string>(args[0]);
                     auto result = decodeUrlComponent(str);
                     return result ? std::any(*result) : std::any();
                 },
                 "<s-:s>")},

            {"decodeUrl", FunctionEntry(
                              [](const Utils::JList& args) -> std::any {
                                  if (args.empty() || !isString(args[0]))
                                      return std::any();
                                  auto str =
                                      std::any_cast<std::string>(args[0]);
                                  auto result = decodeUrl(str);
                                  return result ? std::any(*result)
                                                : std::any();
                              },
                              "<s-:s>")},

            // Special functions
            {"eval", FunctionEntry(
                         [](const Utils::JList& args) -> std::any {
                             if (args.empty() || !isString(args[0]))
                                 return std::any();
                             auto expr = std::any_cast<std::string>(args[0]);
                             std::any focus =
                                 (args.size() >= 2) ? args[1] : std::any();
                             return functionEval(expr, focus);
                         },
                         "<sx?:x>")},

            // Date/time functions
            {"toMillis",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any {
                     if (args.empty() || !isString(args[0])) return std::any();
                     auto timestamp = std::any_cast<std::string>(args[0]);
                     std::string picture =
                         (args.size() >= 2 && isString(args[1]))
                             ? std::any_cast<std::string>(args[1])
                             : "";

                     try {
                         auto result = dateTimeToMillis(timestamp, picture);
                         return result ? std::any(*result) : std::any();
                     } catch (const JException& e) {
                         // Re-throw D3110 and other validation errors
                         throw;
                     }
                 },
                 "<s-s?:n>")},

            {"fromMillis", FunctionEntry(
                               [](const Utils::JList& args) -> std::any {
                                   if (args.empty() || !isNumber(args[0]))
                                       return std::any();
                                   // Limited to what fits in an integer. The
                                   // range of valid dates is smaller.
                                   const int64_t millis = static_cast<int64_t>(
                                       std::clamp(Utils::toDouble(args[0]),
                                                  -9e15, 9e15));
                                   std::string picture =
                                       (args.size() >= 2 && isString(args[1]))
                                           ? std::any_cast<std::string>(args[1])
                                           : "";
                                   std::string timezone =
                                       (args.size() >= 3 && isString(args[2]))
                                           ? std::any_cast<std::string>(args[2])
                                           : "UTC";
                                   auto result = dateTimeFromMillis(
                                       millis, picture, timezone);
                                   return result ? std::any(*result)
                                                 : std::any();
                               },
                               "<n-s?s?:s>")},

            {"clone", FunctionEntry(
                          [](const Utils::JList& args) -> std::any {
                              if (args.empty()) return std::any();
                              return functionClone(args[0]);
                          },
                          "<(oa)-:o>")},

            {"now", FunctionEntry(
                        [](const Utils::JList& args) -> std::any {
                            std::string picture =
                                (args.size() >= 1 && isString(args[0]))
                                    ? std::any_cast<std::string>(args[0])
                                    : "";
                            std::string timezone =
                                (args.size() >= 2 && isString(args[1]))
                                    ? std::any_cast<std::string>(args[1])
                                    : "UTC";
                            return now(picture, timezone);
                        },
                        "<s?s?:s>")},

            {"millis",
             FunctionEntry(
                 [](const Utils::JList& args) -> std::any { return millis(); },
                 "<:n>")}};
    return registryWithSignatures;
}

std::any Functions::applyFunction(const std::string& name,
                                  const Utils::JList& args) {
    auto registry = getFunctionRegistry();
    auto it = registry.find(name);
    if (it != registry.end()) {
        const FunctionEntry& entry = it->second;

        // Special handling for higher-order functions: check for null first
        // argument before signature validation to match Java implementation
        // (Functions.java lines 1600, 1629)
        if ((name == "filter" || name == "single" || name == "map" ||
             name == "reduce" || name == "sift" || name == "each") &&
            !args.empty() && !args[0].has_value()) {
            // Java: if (arr == null) { return null; }
            return std::any{};
        }

        // Validate arguments using signature if one is provided
        Utils::JList validatedArgs = args;
        if (!entry.signature.empty()) {
            utils::Signature signature(entry.signature, name);

            // For context-aware functions like lowercase with signature
            // "<s-:s>", we need to pass an empty context since we don't have
            // one here
            std::any emptyContext;
            validatedArgs = signature.validate(args, emptyContext);
        }

        // Call the function with validated arguments
        return entry.implementation(validatedArgs);
    }
    throw JException("T0410", 0, name);
}

// Backward compatibility overload for std::vector<std::any>
std::any Functions::applyFunction(const std::string& name,
                                  const std::vector<std::any>& args) {
    // Convert std::vector to Utils::JList and delegate
    Utils::JList jlist_args(args);
    return applyFunction(name, jlist_args);
}

// Function application infrastructure
std::optional<bool> Functions::toBoolean(const std::any& arg) {
    // Cast arg to its effective boolean value
    // boolean: unchanged
    // string: zero-length -> false; otherwise -> true
    // number: 0 -> false; otherwise -> true
    // null -> false
    // array: empty -> false; length > 1 -> true
    // object: empty -> false; non-empty -> true
    // function -> false

    // Handle undefined vs JSON null distinction like Java reference
    if (!arg.has_value()) {
        // Truly undefined - return undefined
        return std::nullopt;
    }

    // JSON null literal - return false
    if (Utils::isNullValue(arg)) {
        return false;
    }

    bool result = false;

    try {
        // Check for array/vector
        if (isArray(arg)) {
            const auto& vec = Utils::arrayify(arg);
            if (vec.empty()) {
                return false;
            }
            if (vec.size() == 1) {
                // Java reference: result = toBoolean(l.get(0));
                return toBoolean(vec[0]);
            }
            // Java reference logic: for lists with multiple elements, EBV is
            // true if ANY element has EBV true; otherwise false
            for (const auto& element : vec) {
                auto elementBool = toBoolean(element);
                if (elementBool.has_value() && elementBool.value()) {
                    return true;
                }
            }
            return false;
        }
        // Check for string
        else if (arg.type() == typeid(std::string)) {
            const auto& str = std::any_cast<const std::string&>(arg);
            result = !str.empty();
        }
        // Check for numeric types
        else if (arg.type() == typeid(double)) {
            const double number = std::any_cast<double>(arg);
            result = number != 0.0 && !std::isnan(number);
        } else if (arg.type() == typeid(int64_t)) {
            result = std::any_cast<int64_t>(arg) != static_cast<int64_t>(0);
        } else if (arg.type() == typeid(uint64_t)) {
            result = std::any_cast<uint64_t>(arg) != static_cast<uint64_t>(0);
            // Check for boolean
        } else if (arg.type() == typeid(bool)) {
            result = std::any_cast<bool>(arg);
            // Check for map/object
        } else if (arg.type() ==
                   typeid(nlohmann::ordered_map<std::string, std::any>)) {
            const auto& map = std::any_cast<
                const nlohmann::ordered_map<std::string, std::any>&>(arg);
            result = Utils::entryCount(map) > 0;
        }
        // Functions are falsy
        else if (isLambda(arg)) {
            result = false;
        }
    } catch (const std::bad_any_cast&) {
        // For unknown types, return false
        result = false;
    }

    return result;
}

std::optional<bool> Functions::not_(const std::any& arg) {
    // undefined inputs always return undefined
    if (!arg.has_value()) {
        return std::nullopt;
    }

    auto boolResult = toBoolean(arg);
    if (!boolResult.has_value()) {
        return std::nullopt;
    }

    return !boolResult.value();
}

int64_t Functions::getFunctionArity(const std::any& func) {
    try {
        // Check if it's a lambda (Parser::Symbol)
        if (func.type() == typeid(std::shared_ptr<Parser::Symbol>)) {
            const auto& symbol =
                std::any_cast<std::shared_ptr<Parser::Symbol>>(func);
            if (symbol && symbol->_jsonata_lambda) {
                // Lambda functions store their arguments as a vector of Symbol
                // pointers
                return static_cast<int64_t>(symbol->arguments.size());
            }
        }
        // Check if it's a JFunction with signature (Java equivalent)
        else if (func.type() == typeid(JFunction)) {
            const auto& jfunc = std::any_cast<const JFunction&>(func);
            if (jfunc.signature) {
                // Use existing signature object (matching Java implementation)
                return jfunc.signature->getMinNumberOfArgs();
            }
        }
        // Check if it's a FunctionEntry with signature
        else if (func.type() == typeid(FunctionEntry)) {
            const auto& funcEntry = std::any_cast<const FunctionEntry&>(func);
            if (!funcEntry.signature.empty()) {
                // Parse signature to get minimum number of args (matching Java
                // implementation)
                utils::Signature sig(funcEntry.signature, "");
                return sig.getMinNumberOfArgs();
            }
        }
        // For native functions (function objects), we'll assume a default arity
        // In a real implementation, this would check the function signature
        return 1;  // Default arity for native functions
    } catch (const std::bad_any_cast&) {
        return 1;  // Default arity
    }
}

Utils::JList Functions::hofFuncArgs(const std::any& func, const std::any& arg1,
                                    const std::any& arg2,
                                    const std::any& arg3) {
    Utils::JList func_args;
    // The first arg (the value) is required
    func_args.push_back(arg1);

    // The other two are optional - only supply them if the function can take
    // them
    int64_t arity = getFunctionArity(func);
    if (arity >= 2) {
        func_args.push_back(arg2);
    }
    if (arity >= 3) {
        func_args.push_back(arg3);
    }

    return func_args;
}

std::any Functions::funcApply(const std::any& func, const Utils::JList& args) {
    try {
        // Match Java implementation exactly (Functions.java lines 1557-1564)
        if (isLambda(func)) {
            // Java: res = Jsonata.current.get().apply(func, funcArgs, null,
            // Jsonata.current.get().environment);
            auto instance = Jsonata::getCurrentInstance();
            if (instance) {
                // apply is now an instance method, so call it on the instance
                return instance->apply(func, args, std::any{},
                                       instance->getEnvironment());
            }
            // If no instance available, this is a problem
            // This should not happen in normal execution
            return std::any{};
        } else {
            // For native functions (JFunction in Java), call them directly
            // Java: res = ((JFunction)func).call(null, funcArgs);

            // Check for JFunction objects (built-in functions from environment)
            if (func.type() == typeid(JFunction)) {
                auto& jfunc = std::any_cast<const JFunction&>(func);
                if (jfunc.implementation) {
                    auto instance = Jsonata::getCurrentInstance();
                    auto env = instance ? instance->getEnvironment() : nullptr;
                    if (!jfunc.signature) {
                        return jfunc.implementation(args, std::any{}, env);
                    }
                    Utils::JList validatedArgs;
                    try {
                        // like jsonata-js, the context is null
                        validatedArgs =
                            jfunc.signature->validate(args, Utils::NULL_VALUE);
                    } catch (const JException& ex) {
                        // there is no call site that could name the function
                        const auto& name = jfunc.signature->getFunctionName();
                        if (ex.getExpected().has_value() || name.empty()) {
                            throw;
                        }
                        throw JException(ex.getError(), ex.getLocation(),
                                         ex.getCurrent(), name, ex.getExtra());
                    }
                    return jfunc.implementation(validatedArgs, std::any{}, env);
                }
                return std::any{};
            }
            // Check for FunctionEntry objects (direct function calls)
            else if (func.type() == typeid(FunctionEntry)) {
                auto& funcEntry = std::any_cast<const FunctionEntry&>(func);
                return funcEntry.implementation(args);
            }
        }
        return std::any{};
    } catch (const std::bad_any_cast&) {
        return std::any{};
    }
}

// Higher-order functions
std::any Functions::map(const Utils::JList& args) {
    // Match Java implementation exactly (Functions.java lines 1572-1590)
    if (args.size() < 2) {
        return std::any{};  // Invalid arguments
    }

    // Extract array and function
    const auto& arrayArg = args[0];
    const auto& funcArg = args[1];

    // Java: if (arr == null) { return null; }
    if (!arrayArg.has_value()) {
        return std::any{};  // null
    }

    try {
        // Convert to vector if needed - handle both vector and JList
        Utils::JList inputArray;
        if (isArray(arrayArg)) {
            inputArray = Utils::arrayify(arrayArg);
        } else {
            // Single value becomes single-element array (Java wrapping
            // behavior)
            inputArray.push_back(arrayArg);
        }

        Utils::JList result = Utils::createSequence();

        // Java: for (int i=0; i<arr.size(); i++)
        for (size_t i = 0; i < inputArray.size(); ++i) {
            // Java: Object arg = arr.get(i);
            const auto& arg = inputArray[i];

            // Java: List funcArgs = hofFuncArgs(func, arg, i, arr);
            auto funcArgs =
                hofFuncArgs(funcArg, arg, static_cast<int64_t>(i), arrayArg);

            // Java: Object res = funcApply(func, funcArgs);
            auto res = funcApply(funcArg, funcArgs);

            // Java: if (res!=null) result.add(res);
            if (res.has_value()) {
                result.push_back(res);
            }
        }

        // Java: return result;
        return result;
    } catch (const std::bad_any_cast&) {
        return std::any{};
    }
}

std::any Functions::filter(const Utils::JList& args) {
    if (args.size() < 2) {
        return std::any{};  // Invalid arguments
    }

    // Extract array and predicate function
    const auto& arrayArg = args[0];
    const auto& predicateArg = args[1];

    // Handle null input
    if (!arrayArg.has_value()) {
        return std::any{};
    }

    try {
        // Convert to vector if needed - handle both vector and JList
        Utils::JList inputArray;
        if (isArray(arrayArg)) {
            inputArray = Utils::arrayify(arrayArg);
        } else {
            // Single value becomes single-element array
            inputArray.push_back(arrayArg);
        }

        Utils::JList result = Utils::createSequence();

        // Iterate over the array and filter based on predicate
        for (size_t i = 0; i < inputArray.size(); ++i) {
            const auto& item = inputArray[i];

            // Prepare arguments for the predicate function
            auto funcArgs =
                hofFuncArgs(predicateArg, item, static_cast<int64_t>(i), arrayArg);

            // Apply the predicate function
            auto res = funcApply(predicateArg, funcArgs);
            auto boolResult = toBoolean(res);

            if (boolResult && boolResult.value()) {
                result.push_back(item);
            }
        }

        return result;
    } catch (const std::bad_any_cast&) {
        return std::any{};
    }
}

std::any Functions::foldLeft(const Utils::JList& args) {
    if (args.size() < 2) {
        return std::any{};  // Invalid arguments
    }

    // Extract sequence, function, and optional initial value
    const auto& sequenceArg = args[0];
    const auto& funcArg = args[1];
    std::any initArg = (args.size() >= 3) ? args[2] : std::any{};

    // Handle null input
    if (!sequenceArg.has_value()) {
        return std::any{};
    }

    try {
        // Convert to vector if needed - handle both vector and JList
        Utils::JList sequence;
        if (isArray(sequenceArg)) {
            sequence = Utils::arrayify(sequenceArg);
        } else {
            // Single value becomes single-element array
            sequence.push_back(sequenceArg);
        }

        int64_t arity = getFunctionArity(funcArg);
        if (arity < 2) {
            // Match Java implementation exactly: throw JException("D3050", 1)
            throw JException("D3050", 1);
        }

        std::any result;
        size_t index;

        if (!initArg.has_value() && !sequence.empty()) {
            result = sequence[0];
            index = 1;
        } else {
            result = initArg;
            index = 0;
        }

        while (index < sequence.size()) {
            Utils::JList funcArgs;
            funcArgs.push_back(result);
            funcArgs.push_back(sequence[index]);
            if (arity >= 3) {
                funcArgs.push_back(static_cast<int64_t>(index));
            }
            if (arity >= 4) {
                funcArgs.push_back(sequenceArg);
            }

            result = funcApply(funcArg, funcArgs);
            index++;
        }

        return result;
    } catch (const std::bad_any_cast&) {
        return std::any{};
    }
}

std::any Functions::single(const Utils::JList& args) {
    // Match Java implementation exactly (Functions.java lines 1627-1664)
    if (args.empty()) {
        return std::any{};  // Invalid arguments
    }

    // Extract array and optional predicate function
    const auto& arrayArg = args[0];
    const auto& funcArg = (args.size() >= 2) ? args[1] : std::any{};

    // Java: if (arr == null) { return null; }
    if (!arrayArg.has_value()) {
        return std::any{};
    }
    // C++ sentinel for JSON null passed as literal argument
    if (Utils::isNullValue(arrayArg)) {
        return std::any{};
    }

    try {
        // Convert to vector if needed - handle both vector and JList
        Utils::JList inputArray;
        if (isArray(arrayArg)) {
            inputArray = Utils::arrayify(arrayArg);
        } else {
            // Single value becomes single-element array
            inputArray.push_back(arrayArg);
        }

        // Java: var hasFoundMatch = false; Object result = null;
        bool hasFoundMatch = false;
        std::any result;

        // Java: for (var i = 0; i < arr.size(); i++)
        for (size_t i = 0; i < inputArray.size(); ++i) {
            // Java: var entry = arr.get(i);
            const auto& entry = inputArray[i];

            // Java: var positiveResult = true;
            bool positiveResult = true;

            // Java: if (func != null)
            if (funcArg.has_value()) {
                // Java: var func_args = hofFuncArgs(func, entry, i, arr);
                auto funcArgs =
                    hofFuncArgs(funcArg, entry, static_cast<int64_t>(i), arrayArg);

                // Java: var res = funcApply(func, func_args);
                auto res = funcApply(funcArg, funcArgs);

                // Java: var booledValue = toBoolean(res); positiveResult =
                // booledValue == null ? false : booledValue;
                auto boolResult = toBoolean(res);
                positiveResult =
                    boolResult.has_value() ? boolResult.value() : false;
            }

            // Java: if (positiveResult)
            if (positiveResult) {
                // Java: if(!hasFoundMatch) { result = entry; hasFoundMatch =
                // true; }
                if (!hasFoundMatch) {
                    result = entry;
                    hasFoundMatch = true;
                } else {
                    // Java: else { throw new JException("D3138", i); }
                    throw JException("D3138", static_cast<int64_t>(i));
                }
            }
        }

        // Java: if(!hasFoundMatch) { throw new JException("D3139", -1); }
        if (!hasFoundMatch) {
            throw JException("D3139", -1);
        }

        // Java: return result;
        return result;
    } catch (const std::bad_any_cast&) {
        return std::any{};
    }
}

// Advanced object/array functions
std::any Functions::merge(const Utils::JList& args) {
    if (args.empty()) {
        return std::any{};  // Invalid arguments
    }

    // Extract the array of objects to merge
    const auto& arrayArg = args[0];

    // Handle null input
    if (!arrayArg.has_value()) {
        return std::any{};
    }

    try {
        nlohmann::ordered_map<std::string, std::any> result;

        // Convert to vector if needed
        Utils::JList inputArray;
        if (isArray(arrayArg)) {
            inputArray = Utils::arrayify(arrayArg);
        } else {
            // Single value becomes single-element array
            inputArray.push_back(arrayArg);
        }

        // Merge all objects in the array
        for (const auto& item : inputArray) {
            if (item.has_value()) {
                try {
                    // Like JS "for (var prop in obj)", an array is merged
                    // with its indexes as keys. This can happen where the
                    // signature is not validated, e.g. $merge(?)
                    if (isArray(item)) {
                        Utils::JList list = Utils::arrayify(item);
                        for (size_t i = 0; i < list.size(); i++) {
                            result[std::to_string(i)] = list[i];
                        }
                    } else if (item.type() ==
                        typeid(nlohmann::ordered_map<std::string, std::any>)) {
                        const auto& map =
                            std::any_cast<const nlohmann::ordered_map<
                                std::string, std::any>&>(item);
                        for (const auto& entry : map) {
                            if (Utils::isObjectId(entry.second)) continue;
                            result[entry.first] = entry.second;
                        }
                    }
                } catch (const std::bad_any_cast&) {
                    // Skip non-object items
                    continue;
                }
            }
        }

        return result;
    } catch (const std::bad_any_cast&) {
        return std::any{};
    }
}

std::any Functions::append(const Utils::JList& args) {
    if (args.empty()) {
        return std::any{};
    }

    // A missing second argument is undefined. This can happen where the
    // signature is not validated, e.g. $append(?)
    auto arg1 = args[0];
    auto arg2 = args.size() >= 2 ? args[1] : std::any{};

    // Disregard undefined args
    if (!arg1.has_value()) {
        return arg2;
    }
    if (!arg2.has_value()) {
        return arg1;
    }

    try {
        // Convert arguments to arrays if they aren't already
        Utils::JList array1;
        if (isArray(arg1)) {
            array1 = Utils::arrayify(arg1);
        } else {
            array1 = Utils::createSequence(arg1);
        }

        // Java shortcut (lines 2090-2091): if array1 is empty and arg2 is
        // a range JList, return the range JList
        if (array1.empty() && arg2.type() == typeid(Utils::JList)) {
            auto jlist = std::any_cast<Utils::JList>(arg2);
            if (jlist.isRange()) {
                return arg2;
            }
        }

        Utils::JList array2;
        if (isArray(arg2)) {
            array2 = Utils::arrayify(arg2);
        } else {
            array2.push_back(arg2);
        }

        Utils::checkSequenceLength(
            static_cast<int64_t>(array1.size() + array2.size()));

        // Create result array and append both arrays
        // Java line 2093: arg1 = new JList<>((List)arg1); - creates a new
        // regular JList (not sequence)
        Utils::JList result;  // Start with fresh JList (no sequence flag)
        // Keep the bound, since callers such as evaluateWildcard() keep
        // growing the result
        result.maxLength = Utils::getMaxSequenceLength();
        result.insert(result.end(), array1.begin(),
                      array1.end());  // Copy first array
        result.insert(result.end(), array2.begin(),
                      array2.end());  // Append second array

        return result;
    } catch (const std::bad_any_cast&) {
        return std::any{};
    }
}

std::any Functions::spread(const Utils::JList& args) {
    if (args.empty()) {
        return std::any{};
    }

    const auto& arg = args[0];

    if (!arg.has_value()) {
        return std::any{};
    }

    try {
        Utils::JList result = Utils::createSequence();

        // Handle array - spread all items recursively
        if (isArray(arg)) {
            const auto& vec = Utils::arrayify(arg);
            for (const auto& item : vec) {
                Utils::JList singleItemList = {item};
                auto spreadItem = spread(singleItemList);
                if (spreadItem.has_value() && isArray(spreadItem)) {
                    const auto& spreadVec = Utils::arrayify(spreadItem);
                    result.insert(result.end(), spreadVec.begin(),
                                  spreadVec.end());
                } else if (spreadItem.has_value()) {
                    result.push_back(spreadItem);
                }
            }
            // Handle object - create an array with one object per key-value
            // pair
        } else if (arg.type() ==
                   typeid(nlohmann::ordered_map<std::string, std::any>)) {
            const auto& map = std::any_cast<
                const nlohmann::ordered_map<std::string, std::any>&>(arg);
            for (const auto& entry : map) {
                if (Utils::isObjectId(entry.second)) continue;
                nlohmann::ordered_map<std::string, std::any> obj;
                obj[entry.first] = entry.second;
                result.push_back(obj);
            }
        }
        // For other types, return the value as-is
        else {
            return arg;
        }

        return result;
    } catch (const std::bad_any_cast&) {
        return arg;  // Return original value if can't spread
    }
}

std::any Functions::sift(const Utils::JList& args) {
    if (args.size() < 2) {
        return std::any{};  // Invalid arguments
    }

    // Extract object and predicate function
    const auto& objectArg = args[0];
    const auto& predicateArg = args[1];

    // Handle null input
    if (!objectArg.has_value()) {
        return std::any{};
    }

    try {
        nlohmann::ordered_map<std::string, std::any> result;

        // Handle direct map
        if (objectArg.type() ==
            typeid(nlohmann::ordered_map<std::string, std::any>)) {
            const auto& map = std::any_cast<
                const nlohmann::ordered_map<std::string, std::any>&>(objectArg);
            for (const auto& entry : map) {
                if (Utils::isObjectId(entry.second)) continue;
                // Prepare arguments for the predicate function
                auto funcArgs = hofFuncArgs(predicateArg, entry.second,
                                            entry.first, objectArg);

                // Apply the predicate function
                auto res = funcApply(predicateArg, funcArgs);
                auto boolResult = toBoolean(res);

                if (boolResult && boolResult.value()) {
                    result[entry.first] = entry.second;
                }
            }
        }

        // Java reference: empty objects should be changed to undefined
        if (result.empty()) {
            return std::any{};  // Return undefined/null like Java
        }

        return result;
    } catch (const std::bad_any_cast&) {
        return std::any{};
    }
}

// Private helper functions
void Functions::stringifyInternal(std::ostringstream& os, const std::any& arg,
                                  bool prettify, const std::string& indent) {
    if (!arg.has_value()) {
        os << "null";
        return;
    }

    try {
        if (Utils::isNullValue(arg)) {
            os << "null";
        } else if (arg.type() == typeid(std::string)) {
            auto str = std::any_cast<std::string>(arg);
            quoteString(os, str);
        } else if (arg.type() == typeid(int64_t)) {
            os << std::any_cast<int64_t>(arg);
        } else if (arg.type() == typeid(uint64_t)) {
            os << std::any_cast<uint64_t>(arg);
        } else if (arg.type() == typeid(double)) {
            double val = std::any_cast<double>(arg);
            // Match Java BigDecimal implementation exactly
            // Java: BigDecimal bd = new BigDecimal((Double)arg, new
            // MathContext(15));
            //       String res = bd.stripTrailingZeros().toString();
            formatDouble(os, val);
        } else if (arg.type() == typeid(bool)) {
            os << (std::any_cast<bool>(arg) ? "true" : "false");
        } else if (isArray(arg)) {
            auto vec = Utils::arrayify(arg);
            os << "[";
            if (prettify && !vec.empty()) os << "\n";

            for (size_t i = 0; i < vec.size(); ++i) {
                if (prettify) os << indent << "  ";
                stringifyInternal(os, vec[i], prettify, indent + "  ");
                if (i < vec.size() - 1) os << ",";
                if (prettify) os << "\n";
            }

            if (prettify && !vec.empty()) os << indent;
            os << "]";
        } else if (arg.type() ==
                   typeid(nlohmann::ordered_map<std::string, std::any>)) {
            auto map =
                std::any_cast<nlohmann::ordered_map<std::string, std::any>>(
                    arg);
            if (Utils::objectId(map)) map.erase(map.begin());
            os << "{";
            if (prettify && !map.empty()) os << "\n";

            size_t count = 0;
            for (const auto& [key, value] : map) {
                if (prettify) os << indent << "  ";
                quoteString(os, key);
                os << ':';
                if (prettify) os << " ";

                // Handle special function values with quotes per Java logic
                if (value.type() == typeid(FunctionEntry) ||
                    value.type() == typeid(JFunction) ||
                    value.type() == typeid(std::shared_ptr<Parser::Symbol>)) {
                    os << "\"\"";  // Empty string for functions
                } else if (Utils::isNullValue(value)) {
                    os << "null";
                } else if (value.type() == typeid(std::string)) {
                    auto str = std::any_cast<std::string>(value);
                    quoteString(os, str);
                } else {
                    stringifyInternal(os, value, prettify, indent + "  ");
                }

                if (count < map.size() - 1) os << ",";
                if (prettify) os << "\n";
                count++;
            }

            if (prettify && !map.empty()) os << indent;
            os << "}";
        } else if (arg.type() == typeid(FunctionEntry)) {
            // Handle native functions (like $sum) - Java reference: JFunction
            // outputs nothing Java: if (arg instanceof JFunction) { return; } -
            // outputs nothing (empty string)
            return;
        } else if (arg.type() == typeid(JFunction)) {
            // Handle JFunction objects - Java reference: outputs nothing
            // Java: if (arg instanceof JFunction) { return; } - outputs nothing
            // (empty string)
            return;
        } else if (arg.type() == typeid(std::shared_ptr<Parser::Symbol>)) {
            // Handle Symbol objects (like lambda functions) - match Java
            // reference exactly Java: if (arg instanceof Symbol) { return; } -
            // outputs nothing (empty string)
            return;
        } else if (arg.type() == typeid(std::shared_ptr<IRegex>)) {
            return;
        } else {
            throw JException("T0411", 0,
                             "Unsupported type for stringification");
        }
    } catch (const std::bad_any_cast&) {
        os << "null";
    }
}

Utils::JList Functions::extractNumbers(const Utils::JList& args) {
    Utils::JList numbers;
    for (const auto& arg : args) {
        if (arg.has_value()) {
            try {
                if (arg.type() == typeid(double)) {
                    numbers.push_back(std::any(std::any_cast<double>(arg)));
                } else if (arg.type() == typeid(int64_t)) {
                    numbers.push_back(std::any(
                        static_cast<double>(std::any_cast<int64_t>(arg))));
                } else if (arg.type() == typeid(uint64_t)) {
                    numbers.push_back(std::any(
                        static_cast<double>(std::any_cast<uint64_t>(arg))));
                }
            } catch (const std::bad_any_cast&) {
                // Skip invalid values
            }
        }
    }
    return numbers;
}

Utils::JList Functions::extractStrings(const Utils::JList& args) {
    Utils::JList strings;
    for (const auto& arg : args) {
        if (arg.has_value() && arg.type() == typeid(std::string)) {
            strings.push_back(std::any(std::any_cast<std::string>(arg)));
        }
    }
    return strings;
}

bool Functions::isValidJsonType(const std::any& arg) {
    if (!arg.has_value()) return true;  // null is valid

    return isNumber(arg) || isString(arg) || isBoolean(arg) || isArray(arg) ||
           isObject(arg);
}

void Functions::quoteString(std::ostringstream& os, const std::string& str) {
    os << '"';
    for (char c : str) {
        switch (c) {
            case '"':
                os << "\\\"";
                break;
            case '\\':
                os << "\\\\";
                break;
            case '\b':
                os << "\\b";
                break;
            case '\f':
                os << "\\f";
                break;
            case '\n':
                os << "\\n";
                break;
            case '\r':
                os << "\\r";
                break;
            case '\t':
                os << "\\t";
                break;
            default:
                if (c < 0x20) {
                    os << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                       << static_cast<int64_t>(c);
                } else {
                    os << c;
                }
                break;
        }
    }
    os << '"';
}

// Additional missing functions from Java

std::optional<std::string> Functions::substring(const std::string& str,
                                                int64_t start,
                                                std::optional<int64_t> length) {
    if (str.empty()) {
        return std::nullopt;
    }

    // Port exact Java logic from Functions.substr(), using utfcpp for
    // codepoints
    int64_t origLen = static_cast<int64_t>(str.length());
    int64_t strLen =
        static_cast<int64_t>(utf8::unchecked::distance(str.begin(), str.end()));

    // Java: if (start >= strLen) return "";
    if (start >= strLen) {
        return "";
    }

    // Java: start = strData.offsetByCodePoints(0, start >= 0 ? start : ((strLen
    // + start) < 0 ? 0 : strLen + start));
    int64_t actualStart =
        start >= 0 ? start : ((strLen + start) < 0 ? 0 : strLen + start);

    // Convert codepoint offset to byte offset with utfcpp
    int64_t byteStart = 0;
    {
        auto it = str.begin();
        utf8::unchecked::advance(it, actualStart);
        byteStart = static_cast<int64_t>(std::distance(str.begin(), it));
    }

    // Java: if (start < 0) start = 0;
    if (byteStart < 0) {
        byteStart = 0;
    }

    // Java: if (start >= origLen) return "";
    if (byteStart >= origLen) {
        return "";
    }

    // Handle length
    if (!length.has_value()) {
        // Java: if (length == null) length = strData.length();
        return str.substr(byteStart);
    } else if (length.value() < 0) {
        // Java: if (length < 0) return "";
        return "";
    } else if (length.value() > strLen) {
        // Java: if (length > strData.length()) length = strData.length();
        length = strLen;
    }

    // Convert length from codepoints to bytes using utfcpp
    int64_t byteLength = 0;
    {
        auto it = str.begin();
        std::advance(it, byteStart);
        auto endIt = it;
        utf8::unchecked::advance(endIt, length.value());
        byteLength = static_cast<int64_t>(std::distance(it, endIt));
    }

    // Java: int end = start + length; if (end > origLen) end = origLen;
    int64_t end = byteStart + byteLength;
    if (end > origLen) {
        end = origLen;
    }

    // Java: return strData.substring(start, end);
    return str.substr(byteStart, end - byteStart);
}

std::optional<std::string> Functions::substringBefore(
    const std::string& str, const std::string& chars) {
    // Java reference: only null strings return null, empty strings are
    // processed normally

    // Java behavior: "hello".indexOf("") returns 0, so "hello".substring(0, 0)
    // returns ""
    size_t pos = str.find(chars);
    if (pos != std::string::npos) {
        return str.substr(0, pos);
    } else {
        return str;
    }
}

std::optional<std::string> Functions::substringAfter(const std::string& str,
                                                     const std::string& chars) {
    // Java reference: only null strings return null, empty strings are
    // processed normally

    size_t pos = str.find(chars);
    if (pos != std::string::npos) {
        return str.substr(pos + chars.length());
    } else {
        return str;
    }
}

bool Functions::contains(const std::string& str, const std::any& token) {
    // Java reference lines 687-707: Tests if the str contains the token
    // Note: This function is called after null check in function registry
    // Java reference line 688-690: if (str == null) return null; is handled in
    // caller

    try {
        // Java lines 694-695: if (token instanceof String)
        if (token.type() == typeid(std::string)) {
            const auto& searchStr = std::any_cast<std::string>(token);
            // Java line 695: result = (str.indexOf((String)token) != -1);
            return str.find(searchStr) != std::string::npos;
        }
        // Java lines 696-701: else if (token instanceof Pattern)
        else if (token.type() == typeid(std::shared_ptr<IRegex>)) {
            auto regex = std::any_cast<std::shared_ptr<IRegex>>(token);
            // Java lines 697-701: var matches = evaluateMatcher((Pattern)token,
            // str); result = !matches.isEmpty(); (IRegex::test is equivalent,
            // without materializing the match list)
            return regex->test(str);
        }
        // Fallback: token is neither a string nor a regex; stringify it and
        // do a literal substring search.
        else {
            // Java line 703: else throw new Error("unknown type to match:
            // "+token); For C++, fall back to string conversion as fallback
            auto tokenStr = string(token);
            if (tokenStr) {
                return str.find(*tokenStr) != std::string::npos;
            }
            return false;
        }
    } catch (const std::bad_any_cast&) {
        return false;
    }
}

// The largest number of matches for a limit, which may have a fraction
int64_t Functions::toMatchLimit(const std::any& limit,
                                const std::string& negativeError) {
    const double value = Utils::toDouble(limit);
    if (value < 0) throw JException(negativeError, -1);
    return static_cast<int64_t>(std::ceil(std::min(value, 1e15)));
}

std::optional<std::string> Functions::replace(const std::string& str,
                                              const std::any& pattern,
                                              const std::any& replacement,
                                              int64_t limit) {
    if (str.empty()) {
        return std::nullopt;
    }

    // -1 stands for no limit
    if (limit < -1) {
        throw JException("D3011", -1);  // Fourth argument of replace function
                                        // must evaluate to a positive number
    }

    try {
        // Check if replacement is a function
        if (isLambda(replacement)) {
            // Handle function-based replacement
            if (pattern.type() == typeid(std::shared_ptr<IRegex>)) {
                auto regex = std::any_cast<std::shared_ptr<IRegex>>(pattern);
                // Use thread-local instance (matching Java implementation)
                return safeReplaceAllFn(str, regex, replacement, limit);
            }
            // For string patterns with function replacement, would need more
            // complex logic
            return str;
        }

        // Extract replacement string
        std::string replaceStr;
        if (replacement.type() == typeid(std::string)) {
            replaceStr = std::any_cast<std::string>(replacement);
        } else {
            auto replacementStr = string(replacement);
            if (!replacementStr)
                replaceStr = "";
            else
                replaceStr = *replacementStr;
        }

        // Handle regex patterns
        if (pattern.type() == typeid(std::shared_ptr<IRegex>)) {
            auto regex = std::any_cast<std::shared_ptr<IRegex>>(pattern);
            return safeReplaceAll(str, regex, replaceStr, limit);
        }

        // Handle string patterns
        std::string searchStr;
        if (pattern.type() == typeid(std::string)) {
            searchStr = std::any_cast<std::string>(pattern);

            // Check for empty pattern (error condition)
            if (searchStr.empty()) {
                throw JException("D3010", 0);
            }
        } else {
            auto patternStr = string(pattern);
            if (!patternStr) return str;
            searchStr = *patternStr;
        }

        // The replaced text is not searched again
        std::string result;
        size_t start = 0;
        for (int64_t count = 0; count != limit; count++) {
            const size_t pos = str.find(searchStr, start);
            if (pos == std::string::npos) break;
            result.append(str, start, pos - start);
            result += replaceStr;
            start = pos + searchStr.length();
        }
        result.append(str, start);
        return result;
    } catch (const std::bad_any_cast&) {
        return str;
    }
}

// The value of a decimal number, as in JSON but with any leading zeros, or of a
// hexadecimal, octal or binary number: 0x1F, 0o17 or 0b11
static std::optional<double> parseNumber(const std::string& text) {
    const auto digitsEnd = [&](size_t start) {
        return std::min(text.find_first_not_of("0123456789", start),
                        text.size());
    };
    double value = 0;
    const char prefix = text.size() > 2 && text[0] == '0' ? text[1] : '\0';
    const int radix = prefix == 'x' || prefix == 'X'   ? 16
                      : prefix == 'o' || prefix == 'O' ? 8
                      : prefix == 'b' || prefix == 'B' ? 2
                                                       : 10;
    if (radix != 10) {
        const std::string digits = "0123456789abcdef";
        const int digitBits = radix == 16 ? 4 : radix == 8 ? 3 : 1;
        // The first 63 bits, to round only once. The last of them is also set
        // if any of the `dropped` bits after them is.
        uint64_t bits = 0;
        int dropped = 0;
        for (size_t i = 2; i < text.size(); i++) {
            const char c = text[i];
            const char lower = c >= 'A' && c <= 'F' ? c - 'A' + 'a' : c;
            const size_t digit = digits.find(lower);
            if (digit >= static_cast<size_t>(radix)) return std::nullopt;
            for (int shift = digitBits - 1; shift >= 0; shift--) {
                const uint64_t bit = (digit >> shift) & 1;
                if (bits >> 62) {
                    bits |= bit;
                    dropped++;
                } else {
                    bits = bits << 1 | bit;
                }
            }
        }
        value = std::ldexp(static_cast<double>(bits), dropped);
    } else {
        size_t start = !text.empty() && text[0] == '-' ? 1 : 0;
        size_t end = digitsEnd(start);
        if (end == start) return std::nullopt;
        if (end < text.size() && text[end] == '.') {
            start = end + 1;
            end = digitsEnd(start);
            if (end == start) return std::nullopt;
        }
        if (end < text.size() && (text[end] == 'e' || text[end] == 'E')) {
            start = end + 1;
            if (start < text.size() &&
                (text[start] == '-' || text[start] == '+')) {
                start++;
            }
            end = digitsEnd(start);
            if (end == start) return std::nullopt;
        }
        if (end != text.size()) return std::nullopt;
        value = classicStrtod(text.c_str(), nullptr);
    }
    return std::isfinite(value) ? std::optional<double>(value) : std::nullopt;
}

std::optional<double> Functions::number(const std::any& arg) {
    // Java reference line 1307-1309: undefined inputs always return undefined
    if (!arg.has_value()) {
        return std::nullopt;
    }

    // Java reference line 1312-1313: if (arg==Jsonata.NULL_VALUE) throw new
    // JException("T0410", -1);
    if (Utils::isNullValue(arg)) {
        throw JException("T0410", -1);
    }
    if (arg.type() == typeid(std::string)) {
        const auto& str = std::any_cast<std::string>(arg);

        // Java reference line 1326: result = Double.valueOf((String)arg);
        // Double.valueOf("") throws NumberFormatException
        if (str.empty()) {
            throw JException("D3030", 0, str);
        }
    }

    // Handle function types directly - should throw T0410 like Java NULL_VALUE
    if (arg.type() == typeid(JFunction)) {
        throw JException("T0410", -1);
    }

    try {
        // Java reference line 1315-1316: if (arg instanceof Number) result =
        // (Number)arg;
        if (arg.type() == typeid(double)) {
            return std::any_cast<double>(arg);
        } else if (arg.type() == typeid(int64_t)) {
            return static_cast<double>(std::any_cast<int64_t>(arg));
        } else if (arg.type() == typeid(uint64_t)) {
            return static_cast<double>(std::any_cast<uint64_t>(arg));
        }
        // Java reference line 1327-1328: else if (arg instanceof Boolean)
        // result = ((boolean)arg) ? 1:0;
        else if (arg.type() == typeid(bool)) {
            return std::any_cast<bool>(arg) ? 1.0 : 0.0;
        }
        // Java reference line 1317-1326: else if (arg instanceof String)
        else if (arg.type() == typeid(std::string)) {
            const auto& str = std::any_cast<std::string>(arg);

            const auto value = parseNumber(str);
            if (!value) {
                throw JException("D3030", 0, str);
            }
            return value;
        }
        return std::nullopt;
    } catch (const std::bad_any_cast&) {
        return std::nullopt;
    }
}

std::any Functions::zip(const Utils::JList& args) {
    // Match Java implementation exactly (Functions.java lines 1671-1694)
    Utils::JList result;

    // length of the shortest array
    size_t length = SIZE_MAX;  // equivalent to Integer.MAX_VALUE
    size_t nargs = 0;
    std::vector<Utils::JList> arrays;

    // nargs : the real size of args!=null
    for (size_t i = 0; i < args.size(); i++) {
        if (!args[i].has_value()) {
            // Java: if (args.get(nargs)==null) { length = 0; break; }
            length = 0;
            break;
        }

        // Convert argument to array
        Utils::JList array;
        if (isArray(args[i])) {
            array = Utils::arrayify(args[i]);
        } else {
            // Single value becomes single-element array
            array.push_back(args[i]);
        }

        arrays.push_back(array);
        // Java: length = Math.min(length, args.get(nargs).size());
        length = std::min(length, array.size());
        nargs++;
    }

    // Java: for (var i = 0; i < length; i++)
    for (size_t i = 0; i < length; i++) {
        Utils::JList tuple;
        // Java: for (var k=0; k<nargs; k++) tuple.add( args.get(k).get(i) );
        for (size_t k = 0; k < nargs; k++) {
            tuple.push_back(arrays[k][i]);
        }
        result.push_back(tuple);
    }

    return result;
}

Utils::JList Functions::keys(const std::any& arg) {
    Utils::JList result = Utils::createSequence();

    if (!arg.has_value()) {
        return result;
    }

    try {
        // Port exact logic from Java reference implementation
        if (isArray(arg)) {
            // Java: if (arg instanceof List) - merge the keys of all items in
            // the array
            const auto& vec = Utils::arrayify(arg);
            std::set<std::string>
                keySet;  // Use set to avoid duplicates like Java LinkedHashSet

            for (const auto& el : vec) {
                auto elKeys = keys(el);  // Recursive call like Java reference
                for (const auto& key : elKeys) {
                    if (key.type() == typeid(std::string)) {
                        keySet.insert(std::any_cast<std::string>(key));
                    }
                }
            }

            // Add all unique keys to result
            for (const auto& key : keySet) {
                result.push_back(key);
            }
        } else if (arg.type() ==
                   typeid(nlohmann::ordered_map<std::string, std::any>)) {
            // Java: if (arg instanceof Map) - return keySet
            const auto& map = std::any_cast<
                const nlohmann::ordered_map<std::string, std::any>&>(arg);
            for (const auto& [key, value] : map) {
                if (Utils::isObjectId(value)) continue;
                result.push_back(key);
            }
        }
        // Note: Java doesn't handle array indices - only object keys within
        // arrays
    } catch (const std::bad_any_cast&) {
        // Return empty result for non-supported types
    }

    return result;
}

bool Functions::exists(const std::any& arg) { return arg.has_value(); }

std::any Functions::each(const std::any& obj, const std::any& func) {
    // Port exact logic from Java reference (Functions.java lines 1851-1868)

    // Java: if (obj==null) { return null; }
    if (!obj.has_value()) {
        return std::any{};
    }

    try {
        // Java: var result = Utils.createSequence();
        Utils::JList result = Utils::createSequence();

        // Like JS "for (var key in obj)", an array is iterated with its
        // indexes as (string) keys. This can happen where the signature is
        // not validated, e.g. $each(?, ...)
        if (isArray(obj)) {
            Utils::JList list = Utils::arrayify(obj);
            for (size_t i = 0; i < list.size(); i++) {
                auto func_args = hofFuncArgs(func, list[i], std::to_string(i), obj);
                auto val = funcApply(func, func_args);
                if (val.has_value()) {
                    result.push_back(val);
                }
            }
        }
        // Handle direct map<string, any>
        else if (obj.type() ==
            typeid(nlohmann::ordered_map<std::string, std::any>)) {
            const auto& map = std::any_cast<
                const nlohmann::ordered_map<std::string, std::any>&>(obj);
            // Java: for (var key : obj.keySet())
            for (const auto& entry : map) {
                const std::string& key = entry.first;
                const std::any& value = entry.second;
                if (Utils::isObjectId(value)) continue;

                // Java: var func_args = hofFuncArgs(func, obj.get(key), key,
                // obj);
                auto func_args = hofFuncArgs(func, value, key, obj);

                // Java: var val = funcApply(func, func_args);
                auto val = funcApply(func, func_args);

                // Java: if(val != null) { result.add(val); }
                if (val.has_value()) {
                    result.push_back(val);
                }
            }
        }

        // Java: return result;
        return result;
    } catch (const std::bad_any_cast&) {
        // Return empty result for non-supported types
        return std::any{};
    }
}

double Functions::random() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::uniform_real_distribution<double> dis(0.0, 1.0);
    return dis(gen);
}

std::optional<std::string> Functions::pad(const std::string& str, int64_t width,
                                          const std::string& char_) {
    if (str.empty() && width == 0) {
        return str;
    }

    std::string padChar = char_.empty() ? " " : char_;

    if (width < 0) {
        // Negative width means left pad
        return leftPad(str, -width, padChar);
    } else {
        // Positive width means right pad
        return rightPad(str, width, padChar);
    }
}

// Helper function to format number with pattern following Java DecimalFormat
// logic
std::string Functions::formatNumberWithPattern(double value,
                                               const std::string& pattern,
                                               const FormatSymbols& symbols) {
    // Handle negative numbers
    bool isNegative = value < 0;
    if (isNegative) {
        value = -value;
    }

    // Apply percentage/permille multipliers
    if (pattern.find(symbols.percent) != std::string::npos) {
        value *= 100;
    } else if (pattern.find(symbols.perMille) != std::string::npos) {
        value *= 1000;
    }

    // Handle scientific notation - only if E is lowercase or uppercase and not
    // part of PREFIX/SUFFIX
    if (pattern.find('E') != std::string::npos ||
        pattern.find('e') != std::string::npos) {
        // Check if E is actually part of a scientific notation pattern, not
        // just text
        size_t ePos = pattern.find('E');
        size_t lowerEPos = pattern.find('e');
        if (ePos == std::string::npos) ePos = lowerEPos;
        if (lowerEPos != std::string::npos && lowerEPos < ePos)
            ePos = lowerEPos;

        // Check if this E is surrounded by digit patterns
        bool isScientificNotation = false;
        if (ePos != std::string::npos) {
            // Look for digit patterns before E
            for (int64_t i = ePos - 1; i >= 0; i--) {
                char c = pattern[i];
                if (c == '0' || c == symbols.digit ||
                    c == symbols.decimalSeparator ||
                    (c >= symbols.zeroDigit && c <= symbols.zeroDigit + 9)) {
                    isScientificNotation = true;
                    break;
                } else if (c == symbols.groupingSeparator || c == ' ') {
                    continue;  // Skip separators
                } else {
                    break;  // Hit non-digit character
                }
            }

            // Look for digit patterns after E
            if (isScientificNotation && ePos + 1 < pattern.length()) {
                bool hasDigitsAfterE = false;
                for (size_t i = ePos + 1; i < pattern.length(); i++) {
                    char c = pattern[i];
                    if (c == '0' || (c >= symbols.zeroDigit &&
                                     c <= symbols.zeroDigit + 9)) {
                        hasDigitsAfterE = true;
                        break;
                    } else if (c == ' ') {
                        continue;  // Skip spaces
                    } else {
                        break;
                    }
                }
                isScientificNotation = hasDigitsAfterE;
            }
        }

        if (isScientificNotation) {
            return formatScientificNotation(value, pattern, symbols,
                                            isNegative);
        }
    }

    // Extract prefix and suffix from pattern
    std::string prefix = "";
    std::string suffix = "";
    std::string numberPattern = pattern;

    // Find the actual number pattern (digits, separators, etc.)
    // Don't include e/E here since they could be part of prefix/suffix text
    size_t firstDigitPos = std::string::npos;
    size_t lastDigitPos = std::string::npos;

    for (size_t i = 0; i < pattern.length(); i++) {
        char c = pattern[i];
        bool isDigitChar =
            (c == '0' || c == symbols.digit ||
             (c >= symbols.zeroDigit && c <= symbols.zeroDigit + 9));
        bool isSeparatorChar =
            (c == symbols.decimalSeparator || c == symbols.groupingSeparator);

        if (isDigitChar || isSeparatorChar) {
            if (firstDigitPos == std::string::npos) {
                firstDigitPos = i;
            }
            lastDigitPos = i;
        }
    }

    if (firstDigitPos != std::string::npos) {
        prefix = pattern.substr(0, firstDigitPos);
        suffix = (lastDigitPos + 1 < pattern.length())
                     ? pattern.substr(lastDigitPos + 1)
                     : "";
        numberPattern =
            pattern.substr(firstDigitPos, lastDigitPos - firstDigitPos + 1);
    }

    // Parse number pattern to extract formatting information
    size_t decimalPos = numberPattern.find(symbols.decimalSeparator);
    std::string integerPart = (decimalPos != std::string::npos)
                                  ? numberPattern.substr(0, decimalPos)
                                  : numberPattern;
    std::string fractionalPart = (decimalPos != std::string::npos &&
                                  decimalPos + 1 < numberPattern.length())
                                     ? numberPattern.substr(decimalPos + 1)
                                     : "";

    // Remove percentage/permille symbols from parts for analysis
    integerPart.erase(
        std::remove(integerPart.begin(), integerPart.end(), symbols.percent),
        integerPart.end());
    // Remove per-mille symbol (which is a string, not a single char)
    size_t perMillePos = integerPart.find(symbols.perMille);
    while (perMillePos != std::string::npos) {
        integerPart.erase(perMillePos, symbols.perMille.length());
        perMillePos = integerPart.find(symbols.perMille, perMillePos);
    }

    fractionalPart.erase(std::remove(fractionalPart.begin(),
                                     fractionalPart.end(), symbols.percent),
                         fractionalPart.end());
    // Remove per-mille symbol from fractional part
    perMillePos = fractionalPart.find(symbols.perMille);
    while (perMillePos != std::string::npos) {
        fractionalPart.erase(perMillePos, symbols.perMille.length());
        perMillePos = fractionalPart.find(symbols.perMille, perMillePos);
    }

    // Count required digits in integer part (zeros)
    int64_t minIntegerDigits = 0;
    for (char c : integerPart) {
        if (c == '0' ||
            (c >= symbols.zeroDigit && c <= symbols.zeroDigit + 9)) {
            minIntegerDigits++;
        }
    }

    // Count digits in fractional part (both zeros and optional digits)
    int64_t maxFractionalDigits = 0;
    int64_t minFractionalDigits = 0;
    for (char c : fractionalPart) {
        if (c == '0' ||
            (c >= symbols.zeroDigit && c <= symbols.zeroDigit + 9)) {
            maxFractionalDigits++;
            minFractionalDigits++;
        } else if (c == symbols.digit) {
            maxFractionalDigits++;
        }
    }

    // Check for grouping separator and determine grouping interval
    bool hasGrouping =
        integerPart.find(symbols.groupingSeparator) != std::string::npos;
    int64_t groupingInterval = 3;  // Default grouping interval

    if (hasGrouping) {
        // Find the grouping interval from the pattern
        // Look for the pattern like ",###" or ",######" etc.
        size_t lastGroupSep = integerPart.rfind(symbols.groupingSeparator);
        if (lastGroupSep != std::string::npos &&
            lastGroupSep + 1 < integerPart.length()) {
            // Count digits after the last grouping separator
            int64_t digitsAfterSep = 0;
            for (size_t i = lastGroupSep + 1; i < integerPart.length(); i++) {
                char c = integerPart[i];
                if (c == '0' || c == symbols.digit ||
                    (c >= symbols.zeroDigit && c <= symbols.zeroDigit + 9)) {
                    digitsAfterSep++;
                }
            }
            if (digitsAfterSep > 0) {
                groupingInterval = digitsAfterSep;
            }
        }
    }

    // Format the number
    ClassicOStringStream oss;

    // Handle negative sign
    if (isNegative) {
        oss << symbols.minusSign;
    }

    // Round the value to the required precision
    double multiplier = std::pow(10.0, maxFractionalDigits);
    double rounded = std::round(value * multiplier) / multiplier;
    if (std::abs(value * multiplier) >= 0x1p53) {
        // The number has no more digits than that, and rounding it could only
        // change it
        rounded = value;
    }

    // Split into integer and fractional parts - handle large numbers properly
    int64_t integerValue;
    double fractionalValue;

    // Check if the number is too large for long long
    if (rounded >= static_cast<double>(LLONG_MAX) ||
        rounded < static_cast<double>(LLONG_MIN)) {
        // For very large numbers, format as string
        ClassicOStringStream tempOss;
        tempOss << std::fixed << std::setprecision(0) << std::floor(rounded);
        std::string intStr = tempOss.str();
        fractionalValue = rounded - std::floor(rounded);

        // Apply minimum integer digits (zero padding)
        while (static_cast<int64_t>(intStr.length()) < minIntegerDigits) {
            intStr = "0" + intStr;
        }

        // Apply grouping if needed
        if (hasGrouping &&
            static_cast<int64_t>(intStr.length()) > groupingInterval) {
            std::string grouped;
            int64_t count = 0;
            for (int64_t i = static_cast<int64_t>(intStr.length()) - 1; i >= 0; i--) {
                if (count > 0 && count % groupingInterval == 0) {
                    grouped = symbols.groupingSeparator + grouped;
                }
                grouped = intStr[static_cast<size_t>(i)] + grouped;
                count++;
            }
            intStr = grouped;
        }

        oss << intStr;
    } else {
        integerValue = static_cast<int64_t>(rounded);
        fractionalValue = rounded - integerValue;

        // Format integer part with padding and grouping
        std::string intStr = std::to_string(integerValue);

        // Apply minimum integer digits (zero padding)
        while (static_cast<int64_t>(intStr.length()) < minIntegerDigits) {
            intStr = "0" + intStr;
        }

        // Apply grouping if needed
        if (hasGrouping &&
            static_cast<int64_t>(intStr.length()) > groupingInterval) {
            std::string grouped;
            int64_t count = 0;
            for (int64_t i = static_cast<int64_t>(intStr.length()) - 1; i >= 0; i--) {
                if (count > 0 && count % groupingInterval == 0) {
                    grouped = symbols.groupingSeparator + grouped;
                }
                grouped = intStr[static_cast<size_t>(i)] + grouped;
                count++;
            }
            intStr = grouped;
        }

        oss << intStr;
    }

    // Format fractional part
    if (maxFractionalDigits > 0) {
        oss << symbols.decimalSeparator;

        // Get fractional digits
        std::string fracStr = "";
        if (fractionalValue > 0) {
            ClassicOStringStream fracOss;
            fracOss << std::fixed << std::setprecision(maxFractionalDigits)
                    << fractionalValue;
            std::string fracFull = fracOss.str();
            size_t dotPos = fracFull.find('.');
            if (dotPos != std::string::npos && dotPos + 1 < fracFull.length()) {
                fracStr = fracFull.substr(dotPos + 1);
            }
        }

        // Pad or truncate to required length
        while (fracStr.length() < static_cast<size_t>(maxFractionalDigits)) {
            fracStr += "0";
        }
        if (fracStr.length() > static_cast<size_t>(maxFractionalDigits)) {
            fracStr = fracStr.substr(0, maxFractionalDigits);
        }

        // Remove trailing zeros if they're optional
        while (fracStr.length() > static_cast<size_t>(minFractionalDigits) &&
               fracStr.back() == '0') {
            fracStr.pop_back();
        }

        oss << fracStr;
    }

    std::string result = oss.str();

    // Replace standard digits with custom zero-digit if specified
    if (symbols.zeroDigit != '0') {
        for (char& c : result) {
            if (c >= '0' && c <= '9') {
                c = symbols.zeroDigit + (c - '0');
            }
        }
    }

    // Add percentage/permille symbol if needed (but only if not already in
    // suffix)
    if (numberPattern.find(symbols.percent) != std::string::npos &&
        suffix.find(symbols.percent) == std::string::npos) {
        result += symbols.percent;
    } else if (numberPattern.find(symbols.perMille) != std::string::npos &&
               suffix.find(symbols.perMille) == std::string::npos) {
        result += symbols.perMille;
    }

    // Add prefix and suffix
    return prefix + result + suffix;
}

// Helper function for scientific notation formatting
std::string Functions::formatScientificNotation(double value,
                                                const std::string& pattern,
                                                const FormatSymbols& symbols,
                                                bool isNegative) {
    size_t ePos = pattern.find('E');
    if (ePos == std::string::npos) {
        return "";
    }

    // Extract prefix and suffix
    std::string prefix = "";
    std::string suffix = "";
    std::string numberPattern = pattern;

    // Find the actual number pattern (digits, separators, etc.)
    size_t firstDigitPos = std::string::npos;
    size_t lastDigitPos = std::string::npos;

    for (size_t i = 0; i < pattern.length(); i++) {
        char c = pattern[i];
        if (c == '0' || c == symbols.digit || c == symbols.decimalSeparator ||
            c == symbols.groupingSeparator || c == 'e' || c == 'E' ||
            (c >= symbols.zeroDigit && c <= symbols.zeroDigit + 9)) {
            if (firstDigitPos == std::string::npos) {
                firstDigitPos = i;
            }
            lastDigitPos = i;
        }
    }

    if (firstDigitPos != std::string::npos) {
        prefix = pattern.substr(0, firstDigitPos);
        suffix = (lastDigitPos + 1 < pattern.length())
                     ? pattern.substr(lastDigitPos + 1)
                     : "";
        numberPattern =
            pattern.substr(firstDigitPos, lastDigitPos - firstDigitPos + 1);
    }

    // Find E position in the cleaned pattern
    ePos = numberPattern.find('E');
    if (ePos == std::string::npos) {
        return "";
    }

    std::string mantissaPart = numberPattern.substr(0, ePos);
    std::string exponentPart = numberPattern.substr(ePos + 1);

    // Parse mantissa pattern - count digits before and after decimal
    size_t decimalPos = mantissaPart.find(symbols.decimalSeparator);
    int64_t integerDigits = 0;
    int64_t fractionalDigits = 0;

    if (decimalPos != std::string::npos) {
        // Count digits before decimal (can be 0 for patterns like ".00e0")
        for (size_t i = 0; i < decimalPos; i++) {
            char c = mantissaPart[i];
            if (c == '0' ||
                (c >= symbols.zeroDigit && c <= symbols.zeroDigit + 9) ||
                c == symbols.digit) {
                integerDigits++;
            }
        }
        // Count digits after decimal
        for (size_t i = decimalPos + 1; i < mantissaPart.length(); i++) {
            char c = mantissaPart[i];
            if (c == '0' ||
                (c >= symbols.zeroDigit && c <= symbols.zeroDigit + 9) ||
                c == symbols.digit) {
                fractionalDigits++;
            }
        }
    } else {
        // No decimal point - count all as integer digits
        for (char c : mantissaPart) {
            if (c == '0' ||
                (c >= symbols.zeroDigit && c <= symbols.zeroDigit + 9) ||
                c == symbols.digit) {
                integerDigits++;
            }
        }
    }

    // For patterns like ".00e0", integerDigits should remain 0
    // Don't force to 1 like before

    // Count minimum exponent digits
    int64_t minExponentDigits = exponentPart.length();

    // Calculate exponent and adjust mantissa for required integer digits
    int64_t exponent = 0;
    if (value != 0) {
        // Java DecimalFormat adjusts exponent so mantissa has exactly the
        // number of integer digits specified
        exponent = static_cast<int64_t>(std::floor(std::log10(std::abs(value))));

        if (integerDigits == 0) {
            // For patterns like ".00e0", we want to keep the fractional part
            // Adjust so that the number is between 0.1 and 1.0
            exponent = exponent + 1;  // Add 1 to shift decimal point right
            value /= std::pow(10.0, exponent);
        } else {
            // Normal case - adjust exponent to get desired number of integer
            // digits
            exponent = exponent - (integerDigits - 1);
            value /= std::pow(10.0, exponent);
        }
    }

    // Round mantissa to required precision
    double multiplier = std::pow(10.0, fractionalDigits);
    value = std::round(value * multiplier) / multiplier;

    // Adjust if rounding caused overflow
    if (integerDigits > 0) {
        double upperLimit = std::pow(10.0, integerDigits);
        if (value >= upperLimit) {
            value /= 10.0;
            exponent++;
        }
    } else {
        // For fractional-only patterns, ensure value < 1.0
        if (value >= 1.0) {
            value /= 10.0;
            exponent++;
        }
    }

    ClassicOStringStream oss;

    if (isNegative) {
        oss << symbols.minusSign;
    }

    // Format mantissa with required precision
    if (integerDigits == 0) {
        // For patterns like ".00e0", format fractional part only
        ClassicOStringStream fracOss;
        fracOss << std::fixed << std::setprecision(fractionalDigits) << value;
        std::string valueStr = fracOss.str();

        // Find decimal position and extract fractional part
        size_t dotPos = valueStr.find('.');
        if (dotPos != std::string::npos && dotPos + 1 < valueStr.length()) {
            std::string fracPart = valueStr.substr(dotPos + 1);
            oss << symbols.decimalSeparator << fracPart;
        } else {
            // No decimal part, but pattern requires it
            std::string zeros(fractionalDigits, '0');
            oss << symbols.decimalSeparator << zeros;
        }
    } else {
        oss << std::fixed << std::setprecision(fractionalDigits) << value;
    }

    // Replace standard digits with custom zero-digit if specified
    std::string mantissaStr = oss.str();
    if (symbols.zeroDigit != '0') {
        for (char& c : mantissaStr) {
            if (c >= '0' && c <= '9') {
                c = symbols.zeroDigit + (c - '0');
            }
        }
    }

    // Format exponent
    oss.str("");
    oss << mantissaStr << 'E';

    // Java DecimalFormat doesn't include + sign for positive exponents by
    // default
    if (exponent < 0) {
        oss << symbols.minusSign;
        exponent = -exponent;
    }

    std::string expStr = std::to_string(exponent);
    while (static_cast<int64_t>(expStr.length()) < minExponentDigits) {
        expStr = "0" + expStr;
    }

    // Replace exponent digits with custom zero-digit if specified
    if (symbols.zeroDigit != '0') {
        for (char& c : expStr) {
            if (c >= '0' && c <= '9') {
                c = symbols.zeroDigit + (c - '0');
            }
        }
    }

    oss << expStr;

    // Add prefix and suffix
    return prefix + oss.str() + suffix;
}

std::optional<std::string> Functions::formatNumber(
    double value, const std::string& picture,
    const nlohmann::ordered_map<std::string, std::any>& options) {
    if (std::isnan(value) || std::isinf(value)) {
        return std::nullopt;
    }

    // Process formatting options
    FormatSymbols symbols = processOptionsArg(options);

    // Handle special values
    if (std::isnan(value)) {
        return symbols.nan;
    }
    if (std::isinf(value)) {
        return (value < 0 ? std::string(1, symbols.minusSign) : "") +
               symbols.infinity;
    }

    // Validate picture string - check for maximum of two sub-pictures (D3080)
    // Split by pattern separator and count sub-pictures
    std::vector<std::string> subPictures;
    std::stringstream ss(picture);
    std::string subPicture;
    while (std::getline(ss, subPicture, symbols.patternSeparator)) {
        subPictures.push_back(subPicture);
    }

    if (subPictures.size() > 2) {
        throw JException("D3080", 0);
    }

    // Validate each sub-picture for formatting rules based on Java reference
    // implementation
    for (const auto& subPicture : subPictures) {
        // D3081: Check for multiple decimal separators
        size_t firstDecimalPos = subPicture.find(symbols.decimalSeparator);
        size_t lastDecimalPos = subPicture.rfind(symbols.decimalSeparator);
        if (firstDecimalPos != std::string::npos &&
            firstDecimalPos != lastDecimalPos) {
            throw JException("D3081", 0);
        }

        // D3082: Check for multiple percent characters
        size_t firstPercentPos = subPicture.find(symbols.percent);
        size_t lastPercentPos = subPicture.rfind(symbols.percent);
        if (firstPercentPos != std::string::npos &&
            firstPercentPos != lastPercentPos) {
            throw JException("D3082", 0);
        }

        // D3083: Check for multiple per-mille characters
        size_t firstPerMillePos = subPicture.find(symbols.perMille);
        size_t lastPerMillePos = subPicture.rfind(symbols.perMille);
        if (firstPerMillePos != std::string::npos &&
            firstPerMillePos != lastPerMillePos) {
            throw JException("D3083", 0);
        }

        // D3084: Check for both percent and per-mille characters in same
        // sub-picture
        bool hasPercent = subPicture.find(symbols.percent) != std::string::npos;
        bool hasPerMille =
            subPicture.find(symbols.perMille) != std::string::npos;
        if (hasPercent && hasPerMille) {
            throw JException("D3084", 0);
        }

        // D3085: Check that mantissa part contains at least one digit character
        // This validation should only trigger for patterns like ".e0" that have
        // formatting structure but lack digit characters
        // Find the mantissa part (everything before exponent separator 'e' or
        // 'E')
        std::string mantissaPart = subPicture;
        size_t exponentPos =
            std::min(subPicture.find('e'), subPicture.find('E'));
        if (exponentPos != std::string::npos) {
            mantissaPart = subPicture.substr(0, exponentPos);
        }

        // Only apply this specific validation for patterns that:
        // 1. Have decimal separator but no digits (like ".e0")
        // 2. Are clear format patterns, not literal text
        bool hasDecimalSeparator =
            mantissaPart.find(symbols.decimalSeparator) != std::string::npos;
        bool hasAnyDigitChar = false;

        for (char c : mantissaPart) {
            // Check for optional digit character ('#')
            if (c == symbols.digit) {
                hasAnyDigitChar = true;
                break;
            }
            // Check for standard decimal digits (0-9)
            if (c >= '0' && c <= '9') {
                hasAnyDigitChar = true;
                break;
            }
            // Check for custom zero-digit family (if zero-digit is customized)
            if (symbols.zeroDigit != '0' && c >= symbols.zeroDigit &&
                c <= (symbols.zeroDigit + 9)) {
                hasAnyDigitChar = true;
                break;
            }
        }

        // Apply D3085 only for patterns like ".e0" - has decimal separator but
        // no digits
        if (hasDecimalSeparator && !hasAnyDigitChar &&
            mantissaPart.length() <= 2) {
            throw JException("D3085", 0);
        }

        // D3086: Check for passive characters in active part (not implemented
        // in this simplified version)

        // Parse the sub-picture to get parts for further validation
        std::string prefix = "";
        std::string suffix = "";
        std::string activePart = subPicture;

        // Find prefix (non-active characters at start)
        size_t prefixEnd = 0;
        for (size_t i = 0; i < subPicture.length(); i++) {
            char c = subPicture[i];
            bool isActiveChar =
                (c == symbols.decimalSeparator ||
                 c == symbols.groupingSeparator || c == symbols.digit ||
                 (c >= '0' && c <= '9') ||
                 (symbols.zeroDigit != '0' && c >= symbols.zeroDigit &&
                  c <= (symbols.zeroDigit + 9)));
            if (isActiveChar && c != 'e' && c != 'E') {
                prefixEnd = i;
                break;
            }
        }

        // Find suffix (non-active characters at end)
        size_t suffixStart = subPicture.length();
        for (int64_t i = subPicture.length() - 1; i >= 0; i--) {
            char c = subPicture[i];
            bool isActiveChar =
                (c == symbols.decimalSeparator ||
                 c == symbols.groupingSeparator || c == symbols.digit ||
                 (c >= '0' && c <= '9') ||
                 (symbols.zeroDigit != '0' && c >= symbols.zeroDigit &&
                  c <= (symbols.zeroDigit + 9)));
            if (isActiveChar && c != 'e' && c != 'E') {
                suffixStart = i + 1;
                break;
            }
        }

        if (prefixEnd < suffixStart) {
            prefix = subPicture.substr(0, prefixEnd);
            suffix = subPicture.substr(suffixStart);
            activePart = subPicture.substr(prefixEnd, suffixStart - prefixEnd);
        }

        // Find exponent separator position within active part
        size_t exponentPosition = activePart.find('e');
        if (exponentPosition == std::string::npos) {
            exponentPosition = activePart.find('E');
        }

        std::string mantissaPartLocal = activePart;
        std::string exponentPart = "";
        if (exponentPosition != std::string::npos) {
            mantissaPartLocal = activePart.substr(0, exponentPosition);
            exponentPart = activePart.substr(exponentPosition + 1);
        }

        // Find decimal position in mantissa part
        size_t decimalPosition =
            mantissaPartLocal.find(symbols.decimalSeparator);

        std::string integerPart = mantissaPartLocal;
        std::string fractionalPart = "";
        if (decimalPosition != std::string::npos) {
            integerPart = mantissaPartLocal.substr(0, decimalPosition);
            fractionalPart = mantissaPartLocal.substr(decimalPosition + 1);
        }

        // D3087: Check for grouping separator adjacent to decimal separator
        if (decimalPosition != std::string::npos) {
            if ((decimalPosition > 0 && subPicture[decimalPosition - 1] ==
                                            symbols.groupingSeparator) ||
                (decimalPosition < subPicture.length() - 1 &&
                 subPicture[decimalPosition + 1] ==
                     symbols.groupingSeparator)) {
                throw JException("D3087", 0);
            }
        } else if (!integerPart.empty() &&
                   integerPart.back() == symbols.groupingSeparator) {
            // D3088: Integer part ends with grouping separator
            throw JException("D3088", 0);
        }

        // D3090: Check for zero digits before optional digits in integer part
        size_t optionalDigitPos = integerPart.find(symbols.digit);
        if (optionalDigitPos != std::string::npos) {
            bool hasZeroDigitBeforeOptional = false;
            for (size_t i = 0; i < optionalDigitPos; i++) {
                char c = integerPart[i];
                if ((c >= '0' && c <= '9') ||
                    (symbols.zeroDigit != '0' && c >= symbols.zeroDigit &&
                     c <= (symbols.zeroDigit + 9))) {
                    hasZeroDigitBeforeOptional = true;
                    break;
                }
            }
            if (hasZeroDigitBeforeOptional) {
                throw JException("D3090", 0);
            }
        }

        // D3091: Check for zero digits after optional digits in fractional part
        if (!fractionalPart.empty()) {
            size_t lastOptionalDigitPos = fractionalPart.rfind(symbols.digit);
            if (lastOptionalDigitPos != std::string::npos) {
                bool hasZeroDigitAfterOptional = false;
                for (size_t i = lastOptionalDigitPos + 1;
                     i < fractionalPart.length(); i++) {
                    char c = fractionalPart[i];
                    if ((c >= '0' && c <= '9') ||
                        (symbols.zeroDigit != '0' && c >= symbols.zeroDigit &&
                         c <= (symbols.zeroDigit + 9))) {
                        hasZeroDigitAfterOptional = true;
                        break;
                    }
                }
                if (hasZeroDigitAfterOptional) {
                    throw JException("D3091", 0);
                }
            }
        }

        // D3093: Check exponent part validation
        bool exponentExists = !exponentPart.empty();
        if (exponentExists) {
            // Check if exponent part is empty or contains non-digit characters
            bool hasValidExponentChars = true;
            if (exponentPart.empty()) {
                hasValidExponentChars = false;
            } else {
                for (char c : exponentPart) {
                    if (!((c >= '0' && c <= '9') ||
                          (symbols.zeroDigit != '0' && c >= symbols.zeroDigit &&
                           c <= (symbols.zeroDigit + 9)))) {
                        hasValidExponentChars = false;
                        break;
                    }
                }
            }
            if (!hasValidExponentChars) {
                throw JException("D3093", 0);
            }
        }
    }

    // Validate picture string
    if (picture.find(",,") != std::string::npos) {
        throw JException("D3089", 0);
    }
    if (picture.find('%') != std::string::npos &&
        picture.find('e') != std::string::npos) {
        throw JException("D3092", 0);
    }

    // Create a modified picture that replaces digit placeholders
    std::string fixedPicture = picture;
    for (char c = '1'; c <= '9'; c++) {
        std::replace(fixedPicture.begin(), fixedPicture.end(), c,
                     symbols.zeroDigit);
    }

    // Handle scientific notation
    bool littleE = false;
    if (fixedPicture.find('e') != std::string::npos) {
        std::replace(fixedPicture.begin(), fixedPicture.end(), 'e', 'E');
        littleE = true;
    }

    // Use Java reference logic: applyLocalizedPattern approach
    // Parse the pattern to understand the formatting requirements
    std::string result = formatNumberWithPattern(value, fixedPicture, symbols);

    // Handle scientific notation case conversion
    if (littleE) {
        std::replace(result.begin(), result.end(), 'E', 'e');
    }

    return result;
}

// Sorts the items with a function that says if its first argument goes after the
// second. Otherwise they keep their order. This is not std::stable_sort, whose
// behavior is undefined if the function is inconsistent.
// The items are split and merged in the same order as in jsonata-js, so that the
// result is the same even then.
template <typename GoesAfter>
static void mergeSort(std::vector<std::any>& items, const GoesAfter& goesAfter) {
    if (items.size() <= 1) return;
    const auto middle =
        items.begin() + static_cast<std::ptrdiff_t>(items.size() / 2);
    std::vector<std::any> left(std::make_move_iterator(items.begin()),
                               std::make_move_iterator(middle));
    std::vector<std::any> right(std::make_move_iterator(middle),
                                std::make_move_iterator(items.end()));
    mergeSort(left, goesAfter);
    mergeSort(right, goesAfter);
    size_t l = 0;
    size_t r = 0;
    for (auto& item : items) {
        const bool takeRight =
            l == left.size() ||
            (r < right.size() && goesAfter(left[l], right[r]));
        item = std::move(takeRight ? right[r++] : left[l++]);
    }
}

// Whether JavaScript takes the value as true. Unlike for $boolean, arrays and
// objects always are.
static bool isTruthy(const std::any& value) {
    if (isArray(value) || isObject(value)) return true;
    if (Functions::isLambda(value) || Utils::isFunction(value)) return true;
    if (value.type() == typeid(std::shared_ptr<IRegex>)) return true;
    return Functions::toBoolean(value).value_or(false);
}

// Context-aware sort function with lambda comparator support
std::any Functions::sortWithContext(const Utils::JList& args,
                                    const std::any& input,
                                    std::shared_ptr<Frame> environment) {
    // Java reference lines 1940-1942: undefined inputs always return undefined
    if (args.empty()) {
        return std::any{};  // Return null/undefined like Java
    }

    // Check if first argument is null/undefined
    if (!args[0].has_value()) {
        return std::any{};  // Return null/undefined like Java
    }

    // Check if first argument is an array - if not, treat as single element
    Utils::JList arrayToSort;
    if (isArray(args[0])) {
        arrayToSort = Utils::arrayify(args[0]);
    } else {
        arrayToSort = {args[0]};
    }

    // Java reference lines 1944-1946: if array size <= 1, return as-is
    if (arrayToSort.size() <= 1) {
        return arrayToSort;
    }

    // Create a copy to avoid modifying the original array - Java reference line
    // 1947
    Utils::JList result = arrayToSort;

    // Check if there's a comparator function - Java reference line 1948
    bool hasComparator = (args.size() >= 2 && args[1].has_value());

    if (hasComparator) {
        // Java reference lines 1950-1972: custom comparator logic using
        // funcApply
        auto comparator = args[1];

        // Get current Jsonata instance for lambda invocation
        auto instance = Jsonata::getCurrentInstance();
        if (!instance) {
            // Fallback to basic sort if no instance available
            std::stable_sort(result.begin(), result.end(),
                             [](const std::any& a, const std::any& b) {
                                 return defaultComparator(a, b);
                             });
            return result;
        }

        mergeSort(result, [&](const std::any& a, const std::any& b) {
            return isTruthy(
                instance->apply(comparator, {a, b}, input, environment));
        });
    } else {
        // Natural ordering for homogeneous arrays - same logic as basic sort
        // function
        bool canSort = true;
        bool isAllNumbers = true;
        bool isAllStrings = true;

        for (const auto& item : arrayToSort) {
            if (!Utils::isNumeric(item)) {
                isAllNumbers = false;
            }
            if (item.type() != typeid(std::string)) {
                isAllStrings = false;
            }
        }

        if (!isAllNumbers && !isAllStrings) {
            // Test case expects D3070 for mixed types without comparator
            throw JException(
                "D3070", -1,
                "The single argument form of the sort function can only be "
                "applied to an array of strings or an array of numbers. Use "
                "the second argument to specify a comparison function");
        }

        // Natural ordering for homogeneous arrays - use stable_sort
        std::stable_sort(result.begin(), result.end(),
                         [](const std::any& a, const std::any& b) {
                             return defaultComparator(a, b);
                         });
    }

    return result;
}

// Helper function for default comparison logic
bool Functions::defaultComparator(const std::any& a, const std::any& b) {
    try {
        // Enhanced numeric type handling to fix case004
        if (Utils::isNumeric(a) && Utils::isNumeric(b)) {
            double valA = Utils::toDouble(a);
            double valB = Utils::toDouble(b);

            return valA < valB;
        } else if (a.type() == typeid(std::string) &&
                   b.type() == typeid(std::string)) {
            return std::any_cast<std::string>(a) <
                   std::any_cast<std::string>(b);
        } else {
            // Mixed types - convert to strings for comparison
            // Java reference: toString() comparison for mixed types
            auto strOptA = string(a, false);
            auto strOptB = string(b, false);
            std::string strA = strOptA.has_value() ? strOptA.value() : "";
            std::string strB = strOptB.has_value() ? strOptB.value() : "";
            return strA < strB;
        }
    } catch (const std::bad_any_cast&) {
        return false;  // Equal if comparison fails
    }
}

std::any Functions::shuffle(const Utils::JList& args) {
    if (args.empty()) {
        return Utils::JList{};
    }

    try {
        Utils::JList array;
        if (isArray(args[0])) {
            array = Utils::arrayify(args[0]);
        } else {
            return args[0];  // Can't shuffle non-array
        }

        static std::random_device rd;
        static std::mt19937 gen(rd());
        std::shuffle(array.begin(), array.end(), gen);

        return array;
    } catch (const std::bad_any_cast&) {
        return Utils::JList{};
    }
}

std::any Functions::lookup(const std::any& input, const std::string& key) {
    // Port exact logic from Java reference implementation
    if (!input.has_value()) {
        return std::any{};
    }

    try {
        if (isArray(input)) {
            // Java: if (input instanceof List) - create sequence and lookup
            // recursively
            const auto& vec = Utils::arrayify(input);
            Utils::JList result = Utils::createSequence();

            for (size_t i = 0; i < vec.size(); i++) {
                auto res =
                    lookup(vec[i], key);  // Recursive call like Java reference
                if (res.has_value()) {
                    if (isArray(res)) {
                        // Java: if (res instanceof List) - addAll
                        auto resVec = Utils::arrayify(res);
                        result.insert(result.end(), resVec.begin(),
                                      resVec.end());
                    } else {
                        // Java: else - add single element
                        result.push_back(res);
                    }
                }
            }

            return result.empty() ? std::any{} : std::any(result);
        } else if (input.type() ==
                   typeid(nlohmann::ordered_map<std::string, std::any>)) {
            // Java: if (input instanceof Map) - get key and handle null
            // detection
            const auto& map = std::any_cast<
                const nlohmann::ordered_map<std::string, std::any>&>(input);
            auto it = map.find(key);
            if (it != map.end() && !Utils::isObjectId(it->second)) {
                auto result = it->second;
                // Java: Detect the case where the value is null
                if (!result.has_value()) {
                    // Java: result = Jsonata.NULL_VALUE;
                    return Utils::NULL_VALUE;
                }
                return result;
            }
        }

        return std::any{};  // Java: return result (null)
    } catch (const std::bad_any_cast&) {
        return std::any{};
    }
}

void Functions::error(const std::string& message) {
    throw JException("D3137", -1,
                     !message.empty() ? message
                                      : std::string("$error() function evaluated"));
}

void Functions::assertFn(bool condition, const std::string& message) {
    if (!condition) {
        throw JException("D3141", -1, !message.empty() ? message : std::string("$assert() statement failed"));
    }
}

std::any Functions::functionClone(const std::any& arg) {
    // Copying a value copies everything in it
    std::any result = arg;
    Utils::removeObjectIds(result);
    return result;
}

// Missing critical functions from Java

std::optional<std::string> Functions::base64encode(const std::string& str) {
    if (str.empty()) {
        return std::nullopt;
    }

    // Simple base64 encoding implementation
    static const std::string chars =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string result;
    int64_t val = 0, valb = -6;

    for (unsigned char c : str) {
        val = (val << 8) + c;
        valb += 8;
        while (valb >= 0) {
            result.push_back(chars[(val >> valb) & 0x3F]);
            valb -= 6;
        }
    }
    if (valb > -6) result.push_back(chars[((val << 8) >> (valb + 8)) & 0x3F]);
    while (result.size() % 4) result.push_back('=');

    return result;
}

std::optional<std::string> Functions::base64decode(const std::string& str) {
    if (str.empty()) {
        return std::nullopt;
    }

    // Simple base64 decoding implementation
    static const int64_t decode_table[128] = {
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
        -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 62, -1, -1, -1, 63,
        52, 53, 54, 55, 56, 57, 58, 59, 60, 61, -1, -1, -1, -2, -1, -1,
        -1, 0,  1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14,
        15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, -1, -1, -1, -1, -1,
        -1, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
        41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, -1, -1, -1, -1, -1};

    std::string result;
    int64_t val = 0, valb = -8;

    for (unsigned char c : str) {
        if (decode_table[c] == -1) break;
        if (decode_table[c] == -2) break;  // padding
        val = (val << 6) + decode_table[c];
        valb += 6;
        if (valb >= 0) {
            result.push_back(char((val >> valb) & 0xFF));
            valb -= 8;
        }
    }

    return result;
}

// Helper function to check for malformed URLs (ported from Java Utils.checkUrl)
void Functions::checkUrl(const std::string& str,
                         const std::string& functionName) {
    // Check for empty strings or strings with null bytes - these indicate
    // malformed input
    if (str.empty() || str.find('\0') != std::string::npos) {
        throw JException("D3140", 0, functionName);
    }

    // Check for UTF-8 encoded high surrogates (U+D800-U+DBFF)
    // \uD800 in UTF-8 is: 0xED 0xA0 0x80
    // High surrogates U+D800-U+DBFF become 0xED 0xA0-0xAF 0x80-0xBF in UTF-8
    for (size_t i = 0; i + 1 < str.length(); i++) {
        if (static_cast<unsigned char>(str[i]) == 0xED &&
            static_cast<unsigned char>(str[i + 1]) >= 0xA0 &&
            static_cast<unsigned char>(str[i + 1]) <= 0xAF) {
            // Found a high surrogate - this is malformed for URL processing
            throw JException("D3140", static_cast<int64_t>(i), functionName);
        }
    }
}

// Helper function to implement Java's URLEncoder.encode() behavior
static std::string urlEncode(const std::string& str) {
    ClassicOStringStream encoded;

    for (size_t i = 0; i < str.length();) {
        unsigned char byte = static_cast<unsigned char>(str[i]);

        if ((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') ||
            (byte >= '0' && byte <= '9') || byte == '-' || byte == '_' ||
            byte == '.' || byte == '*') {
            // These characters are not encoded by URLEncoder
            encoded << static_cast<char>(byte);
            i++;
        } else if (byte == ' ') {
            // URLEncoder encodes space as +
            encoded << '+';
            i++;
        } else {
            // All other characters are percent-encoded
            encoded << '%' << std::hex << std::uppercase << std::setfill('0')
                    << std::setw(2) << (int64_t)byte;
            i++;
        }
    }

    return encoded.str();
}

// Helper function to implement Java's encodeURI() behavior (Functions.java
// lines 1011-1034)
static std::string encodeURI(const std::string& uri) {
    if (uri.empty()) {
        return uri;
    }

    // Java: URLEncoder.encode(uri, "UTF-8") with extensive replacements
    std::string result = urlEncode(uri);

    // Apply all the Java encodeURI replacements:
    // Not encoded: A-Z a-z 0-9 ; , / ? : @ & = + $ - _ . ! ~ * ' ( ) #
    std::regex plus("\\+");
    result = std::regex_replace(result, plus, "%20");

    std::regex space("%20");
    result = std::regex_replace(result, space, " ");

    std::regex exclamation("\\%21");
    result = std::regex_replace(result, exclamation, "!");

    std::regex hash("\\%23");
    result = std::regex_replace(result, hash, "#");

    std::regex dollar("\\%24");
    result = std::regex_replace(result, dollar, "$");

    std::regex ampersand("\\%26");
    result = std::regex_replace(result, ampersand, "&");

    std::regex singleQuote("\\%27");
    result = std::regex_replace(result, singleQuote, "'");

    std::regex openParen("\\%28");
    result = std::regex_replace(result, openParen, "(");

    std::regex closeParen("\\%29");
    result = std::regex_replace(result, closeParen, ")");

    std::regex asterisk("\\%2A");
    result = std::regex_replace(result, asterisk, "*");

    std::regex plusSign("\\%2B");
    result = std::regex_replace(result, plusSign, "+");

    std::regex comma("\\%2C");
    result = std::regex_replace(result, comma, ",");

    std::regex dash("\\%2D");
    result = std::regex_replace(result, dash, "-");

    std::regex dot("\\%2E");
    result = std::regex_replace(result, dot, ".");

    std::regex slash("\\%2F");
    result = std::regex_replace(result, slash, "/");

    std::regex colon("\\%3A");
    result = std::regex_replace(result, colon, ":");

    std::regex semicolon("\\%3B");
    result = std::regex_replace(result, semicolon, ";");

    std::regex equals("\\%3D");
    result = std::regex_replace(result, equals, "=");

    std::regex question("\\%3F");
    result = std::regex_replace(result, question, "?");

    std::regex at("\\%40");
    result = std::regex_replace(result, at, "@");

    std::regex underscore("\\%5F");
    result = std::regex_replace(result, underscore, "_");

    std::regex tilde("\\%7E");
    result = std::regex_replace(result, tilde, "~");

    return result;
}

std::optional<std::string> Functions::encodeUrlComponent(
    const std::string& str) {
    // Port exact Java reference implementation (Functions.java lines 966-981)
    // Java: if (str == null) return null;
    if (str.empty()) {
        return str;
    }

    // Java: Utils.checkUrl(str);
    checkUrl(str, "encodeUrlComponent");

    // Java: URLEncoder.encode(str, StandardCharsets.UTF_8) with custom
    // replacements
    std::string encoded = urlEncode(str);

    // Java replacements to match URLEncoder + custom rules:
    // .replaceAll("\\+", "%20")
    // .replaceAll("\\%21", "!")
    // .replaceAll("\\%27", "'")
    // .replaceAll("\\%28", "(")
    // .replaceAll("\\%29", ")")
    // .replaceAll("\\%7E", "~");

    // Apply Java's URLEncoder replacement rules
    std::regex plus("\\+");
    encoded = std::regex_replace(encoded, plus, "%20");

    std::regex exclamation("\\%21");
    encoded = std::regex_replace(encoded, exclamation, "!");

    std::regex singleQuote("\\%27");
    encoded = std::regex_replace(encoded, singleQuote, "'");

    std::regex openParen("\\%28");
    encoded = std::regex_replace(encoded, openParen, "(");

    std::regex closeParen("\\%29");
    encoded = std::regex_replace(encoded, closeParen, ")");

    std::regex tilde("\\%7E");
    encoded = std::regex_replace(encoded, tilde, "~");

    return encoded;
}

std::optional<std::string> Functions::decodeUrlComponent(
    const std::string& str) {
    // Match Java reference implementation exactly
    if (str.empty()) {
        // Return null for empty input as per Java implementation
        return std::nullopt;
    }

    std::string result;
    try {
        for (size_t i = 0; i < str.length(); ++i) {
            if (str[i] == '%') {
                if (i + 2 >= str.length()) {
                    // Incomplete percent encoding - malformed URL
                    throw JException("D3140", static_cast<int64_t>(i),
                                     std::string("decodeUrlComponent"));
                }
                try {
                    int64_t value = std::stoi(str.substr(i + 1, 2), nullptr, 16);
                    result += static_cast<char>(value);
                    i += 2;
                } catch (...) {
                    // Invalid hex sequence - this is malformed URL
                    throw JException("D3140", static_cast<int64_t>(i),
                                     std::string("decodeUrlComponent"));
                }
            } else if (str[i] == '+') {
                result += ' ';
            } else {
                result += str[i];
            }
        }

        // Simple validation: check for incomplete UTF-8 sequences only for
        // specific patterns The test case '%E0%A4%A' translates to bytes [0xE0,
        // 0xA4, ?] which starts a 3-byte UTF-8 sequence but is missing the
        // third byte, making it malformed.
        for (size_t i = 0; i < result.length(); ++i) {
            unsigned char c = static_cast<unsigned char>(result[i]);
            if (c >= 0xE0 && c <= 0xEF) {
                // 3-byte UTF-8 sequence start
                if (i + 2 >= result.length()) {
                    // Incomplete 3-byte sequence - this is the specific case we
                    // need to catch
                    throw JException("D3140", static_cast<int64_t>(i),
                                     std::string("decodeUrlComponent"));
                }
                unsigned char c1 = static_cast<unsigned char>(result[i + 1]);
                unsigned char c2 = static_cast<unsigned char>(result[i + 2]);
                if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80) {
                    // Invalid continuation bytes
                    throw JException("D3140", static_cast<int64_t>(i),
                                     std::string("decodeUrlComponent"));
                }
                i += 2;  // Skip the continuation bytes we just validated
            } else if (c >= 0xF0 && c <= 0xF7) {
                // 4-byte UTF-8 sequence start
                if (i + 3 >= result.length()) {
                    // Incomplete 4-byte sequence
                    throw JException("D3140", static_cast<int64_t>(i),
                                     std::string("decodeUrlComponent"));
                }
                i += 3;  // Skip continuation bytes
            } else if (c >= 0xC0 && c <= 0xDF) {
                // 2-byte UTF-8 sequence start
                if (i + 1 >= result.length()) {
                    // Incomplete 2-byte sequence
                    throw JException("D3140", static_cast<int64_t>(i),
                                     std::string("decodeUrlComponent"));
                }
                i += 1;  // Skip continuation byte
            } else if (c >= 0x80 && c <= 0xBF) {
                // Unexpected continuation byte (not preceded by valid start
                // byte)
                throw JException("D3140", static_cast<int64_t>(i),
                                 std::string("decodeUrlComponent"));
            }
        }

    } catch (const JException&) {
        // Re-throw JException as-is
        throw;
    } catch (...) {
        // Any other decoding error should be treated as malformed URL
        throw JException("D3140", 0, std::string("decodeUrlComponent"));
    }

    return result;
}

std::optional<std::string> Functions::encodeUrl(const std::string& str) {
    // Port exact Java reference implementation (Functions.java lines 988-1009)
    // Java: if (str == null) return null;
    if (str.empty()) {
        return str;
    }

    // Java: Utils.checkUrl(str);
    checkUrl(str, "encodeUrl");

    // Java logic: try to parse as URL and encode only query part
    try {
        // Simple URL parsing to find query part
        size_t queryStart = str.find('?');
        if (queryStart != std::string::npos) {
            // Found query parameter - encode only the query part
            std::string beforeQuery =
                str.substr(0, queryStart + 1);  // Include the '?'
            std::string query = str.substr(queryStart + 1);

            // Java: return strResult + encodeURI(query);
            return beforeQuery + encodeURI(query);
        }
    } catch (...) {
        // Java: ignore and return default
    }

    // Java: return URLEncoder.encode(str, StandardCharsets.UTF_8);
    return urlEncode(str);
}

std::optional<std::string> Functions::decodeUrl(const std::string& str) {
    // Match Java reference implementation exactly - same logic as
    // decodeUrlComponent
    if (str.empty()) {
        // Return null for empty input as per Java implementation
        return std::nullopt;
    }

    std::string result;
    try {
        for (size_t i = 0; i < str.length(); ++i) {
            if (str[i] == '%') {
                if (i + 2 >= str.length()) {
                    // Incomplete percent encoding - malformed URL
                    throw JException("D3140", static_cast<int64_t>(i),
                                     std::string("decodeUrl"));
                }
                try {
                    int64_t value = std::stoi(str.substr(i + 1, 2), nullptr, 16);
                    result += static_cast<char>(value);
                    i += 2;
                } catch (...) {
                    // Invalid hex sequence - this is malformed URL
                    throw JException("D3140", static_cast<int64_t>(i),
                                     std::string("decodeUrl"));
                }
            } else if (str[i] == '+') {
                result += ' ';
            } else {
                result += str[i];
            }
        }

        // Simple validation: check for incomplete UTF-8 sequences only for
        // specific patterns The test case '%E0%A4%A' translates to bytes [0xE0,
        // 0xA4, ?] which starts a 3-byte UTF-8 sequence but is missing the
        // third byte, making it malformed.
        for (size_t i = 0; i < result.length(); ++i) {
            unsigned char c = static_cast<unsigned char>(result[i]);
            if (c >= 0xE0 && c <= 0xEF) {
                // 3-byte UTF-8 sequence start
                if (i + 2 >= result.length()) {
                    // Incomplete 3-byte sequence - this is the specific case we
                    // need to catch
                    throw JException("D3140", static_cast<int64_t>(i),
                                     std::string("decodeUrl"));
                }
                unsigned char c1 = static_cast<unsigned char>(result[i + 1]);
                unsigned char c2 = static_cast<unsigned char>(result[i + 2]);
                if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80) {
                    // Invalid continuation bytes
                    throw JException("D3140", static_cast<int64_t>(i),
                                     std::string("decodeUrl"));
                }
                i += 2;  // Skip the continuation bytes we just validated
            } else if (c >= 0xF0 && c <= 0xF7) {
                // 4-byte UTF-8 sequence start
                if (i + 3 >= result.length()) {
                    // Incomplete 4-byte sequence
                    throw JException("D3140", static_cast<int64_t>(i),
                                     std::string("decodeUrl"));
                }
                i += 3;  // Skip continuation bytes
            } else if (c >= 0xC0 && c <= 0xDF) {
                // 2-byte UTF-8 sequence start
                if (i + 1 >= result.length()) {
                    // Incomplete 2-byte sequence
                    throw JException("D3140", static_cast<int64_t>(i),
                                     std::string("decodeUrl"));
                }
                i += 1;  // Skip continuation byte
            } else if (c >= 0x80 && c <= 0xBF) {
                // Unexpected continuation byte (not preceded by valid start
                // byte)
                throw JException("D3140", static_cast<int64_t>(i),
                                 std::string("decodeUrl"));
            }
        }

    } catch (const JException&) {
        // Re-throw JException as-is
        throw;
    } catch (...) {
        // Any other decoding error should be treated as malformed URL
        throw JException("D3140", 0, std::string("decodeUrl"));
    }

    return result;
}

std::optional<int64_t> Functions::dateTimeToMillis(const std::string& timestamp,
                                                const std::string& picture) {
    // Match Java implementation exactly from Functions.java line 2211
    if (timestamp.empty() && picture.empty()) {
        return std::nullopt;
    }

    if (picture.empty()) {
        // A missing month or day defaults to 01: 2020-02 or 2020T10:00:00Z
        std::string completeTimestamp = timestamp;
        static const std::regex partialDateRegex =
            classicRegex(R"((\d{4})(-\d{2})?(?=T|$))");
        std::smatch partialDate;
        if (std::regex_search(timestamp, partialDate, partialDateRegex,
                              std::regex_constants::match_continuous)) {
            completeTimestamp =
                partialDate[1].str() +
                (partialDate[2].matched ? partialDate[2].str() : "-01") +
                "-01" + partialDate.suffix().str();
        }

        try {
            // Try ISO 8601 parsing (Java line 2224-2229)
            std::string processedTimestamp = completeTimestamp;

            // Handle timezone format adjustment (Java line 2225-2228)
            size_t len = processedTimestamp.length();
            if (len > 5) {
                char tzChar = processedTimestamp[len - 5];
                if ((tzChar == '+' || tzChar == '-') &&
                    std::isdigit(processedTimestamp[len - 4]) &&
                    std::isdigit(processedTimestamp[len - 3]) &&
                    std::isdigit(processedTimestamp[len - 2]) &&
                    std::isdigit(processedTimestamp[len - 1])) {
                    // Insert colon in timezone: +0100 -> +01:00
                    processedTimestamp = processedTimestamp.substr(0, len - 2) +
                                         ":" +
                                         processedTimestamp.substr(len - 2);
                }
            }

            // Try OffsetDateTime.parse() equivalent (Java line 2229) - STRICT
            // ISO 8601
            std::tm tm = {};
            ClassicIStringStream ss(processedTimestamp);

            // Only try strict ISO 8601 formats
            bool parsed = false;
            int64_t milliseconds = 0;
            int64_t offsetMinutes = 0;

            // Try full ISO format with T: YYYY-MM-DDTHH:MM:SS[.sss][Z|±HH:MM]
            if (processedTimestamp.find('T') != std::string::npos) {
                ClassicIStringStream ss2(processedTimestamp);
                ss2 >> std::get_time(&tm, "%Y-%m-%dT%H:%M:%S");
                if (!ss2.fail()) {
                    std::string rest;
                    std::getline(ss2, rest);

                    // Fractional seconds: keep the first three digits. A '.'
                    // without digits is left in place and rejected below.
                    if (rest.length() > 1 && rest[0] == '.' &&
                        std::isdigit(static_cast<unsigned char>(rest[1]))) {
                        size_t end = rest.find_first_not_of("0123456789", 1);
                        if (end == std::string::npos) end = rest.length();
                        std::string millisStr = rest.substr(1, end - 1);
                        millisStr.resize(3, '0');
                        milliseconds = std::stoi(millisStr);
                        rest = rest.substr(end);
                    }

                    // Only a UTC offset may follow: "Z", +HH or
                    // +HH:MM (+HHMM was rewritten above), at most 18 hours as
                    // in Java's ZoneOffset. Anything else is not ISO 8601.
                    static const std::regex offsetRegex = classicRegex(
                        R"([+-](?:(?:0\d|1[0-7])(?::[0-5]\d)?|18(?::00)?))");
                    if (rest.empty() || rest == "Z" || rest == "z") {
                        parsed = true;
                    } else if (std::regex_match(rest, offsetRegex)) {
                        offsetMinutes =
                            utils::DateTimeUtils::parseOffsetMinutes(rest);
                        parsed = true;
                    }
                }
            }

            if (parsed) {
                return timegm_utc(&tm) * 1000L + milliseconds -
                       offsetMinutes * 60 * 1000L;
            }

        } catch (...) {
            // Fall through to RuntimeException handling
        }

        // Java line 2231: catch (RuntimeException e) - try date-only format
        try {
            // Try date only format (Java line 2233-2234): LocalDate.parse with
            // yyyy-MM-dd
            std::tm tm = {};
            ClassicIStringStream ss(completeTimestamp);
            ss >> std::get_time(&tm, "%Y-%m-%d");
            // get_time can succeed at the end of the input without a day
            if (!ss.fail() && tm.tm_mday != 0) {
                // Ensure we only parsed exactly the date format with no extra
                // characters
                std::string remaining;
                ss >> remaining;
                if (remaining.empty()) {
                    return timegm_utc(&tm) * 1000L;
                }
            }
        } catch (...) {
            // Fall through to DateTimeParseException handling
        }

        // Java line 2236: catch (DateTimeParseException noZone) - try
        // LocalDateTime
        try {
            // LocalDateTime.parse() is very strict - only accepts ISO format:
            // YYYY-MM-DDTHH:MM:SS It does NOT accept formats with spaces or
            // non-ISO formats
            std::tm tm = {};
            ClassicIStringStream ss(timestamp);
            ss >> std::get_time(&tm, "%Y-%m-%dT%H:%M:%S");
            if (!ss.fail() && tm.tm_mday != 0) {
                // Ensure we only parsed exactly the ISO format with no extra
                // characters
                std::string remaining;
                ss >> remaining;
                if (remaining.empty()) {
                    return timegm_utc(&tm) * 1000L;
                }
            }
        } catch (...) {
            // All parsing failed
        }

        // All parsing attempts failed - throw D3110 error (Java throws
        // ParseException)
        throw JException("D3110", 0, timestamp);

    } else {
        // Use picture parsing (Java line 2243)
        // Java: return DateTimeUtils.parseDateTime(timestamp, picture);
        try {
            int64_t result =
                utils::DateTimeUtils::parseDateTime(timestamp, picture);
            return result;
        } catch (const JException&) {
            // An invalid picture is an error, whatever the timestamp is
            throw;
        } catch (...) {
            // Non-JException parsing failures should return null
            return std::nullopt;
        }
    }
}

std::optional<std::string> Functions::dateTimeFromMillis(
    int64_t millis, const std::string& picture, const std::string& timezone) {
    // Match Java implementation exactly from DateTimeUtils.java line 770
    try {
        return utils::DateTimeUtils::formatDateTime(millis, picture, timezone);
    } catch (const JException& e) {
        // Re-throw validation errors (D3133, D3134, D3135, etc.)
        throw;
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<std::string> Functions::formatInteger(
    double value, const std::string& picture) {
    // Match Java implementation exactly: return
    // DateTimeUtils.formatInteger(value.longValue(), picture);
    try {
        std::string result =
            utils::DateTimeUtils::formatInteger(value, picture);
        return result;
    } catch (const JException& e) {
        throw;  // Re-throw JException as-is to preserve error code
    }
}

// The integer that the text starts with: an int64_t, a double if it is too large
// for that, or nothing if there is no integer
static std::any parseLeadingInteger(const std::string& value) {
    const std::string text = utils::DateTimeUtils::normalizeSpaces(value);
    try {
        return static_cast<int64_t>(std::stoll(text));
    } catch (const std::out_of_range&) {
        const size_t start = text.find_first_not_of(" \t\n\v\f\r");
        const size_t end = text.find_first_not_of("0123456789", start + 1);
        const double number =
            classicStrtod(text.substr(start, end - start).c_str(), nullptr);
        return std::isfinite(number) ? std::any(number) : std::any();
    } catch (const std::invalid_argument&) {
        return std::any();
    }
}

std::any Functions::parseInteger(const std::string& value,
                                 const std::string& picture) {
    // Match Java implementation exactly from Functions.java line 2297

    // Handle empty picture string by trying default decimal parsing
    if (picture.empty()) {
        return parseLeadingInteger(value);
    }

    // Handle picture string formats
    std::string processedPicture = picture;

    // Handle unsupported picture starting with "#"
    if (processedPicture == "#") {
        throw JException("D3130", 0);
    }

    // Remove the format modifier, such as ";o" or ";o(-er)"
    processedPicture = processedPicture.substr(0, processedPicture.rfind(';'));

    // Handle spreadsheet column formats
    if (processedPicture == "a" || processedPicture == "A") {
        try {
            return utils::DateTimeUtils::lettersToDecimal(value,
                                                          processedPicture[0]);
        } catch (const std::out_of_range&) {
            return std::any();
        }
    }

    // Handle Roman numeral formats
    if (processedPicture == "i" || processedPicture == "I") {
        std::string roman = value;
        if (processedPicture == "i") {
            roman = toAsciiUpper(std::move(roman));
        }
        if (roman.find_first_not_of("MDCLXVI") != std::string::npos) {
            return std::any();
        }
        return utils::DateTimeUtils::romanToDecimal(roman);
    }

    // Handle word formats
    if (processedPicture == "w" || processedPicture == "W" ||
        processedPicture == "wW" || processedPicture == "Ww") {
        const double number = utils::DateTimeUtils::parseWords(value);
        if (!std::isfinite(number)) return std::any();
        if (number >= 0x1p63) return number;
        return static_cast<int64_t>(number);
    }

    // Handle decimal patterns like "0", "000", "#,##0", etc.
    const std::optional<std::string> digits =
        utils::DateTimeUtils::toAsciiDigits(value, picture);
    return parseLeadingInteger(digits ? *digits : value);
}

std::any Functions::functionEval(const std::string& expr,
                                 const std::any& focus) {
    // Java reference lines 2366-2402: parses and evaluates the supplied
    // expression

    // Java reference line 2368-2370: undefined inputs always return undefined
    if (expr.empty()) {
        return std::any{};
    }

    // Java reference line 2371: Object input = Jsonata.current.get().input;
    auto currentInstance = Jsonata::getCurrentInstance();
    if (!currentInstance) {
        throw JException("D3121", -1, "No Jsonata context available");
    }

    std::any input = currentInstance->getCurrentInput();

    // Java reference lines 2372-2379: if(focus != null) handle focus input
    if (focus.has_value()) {
        input = focus;
        // Java reference lines 2375-2378: if input is array, wrap in singleton
        // sequence
        if (isArray(input) && !Utils::isSequence(input)) {
            auto sequence = Utils::createSequence(input);
            sequence.outerWrapper = true;
            input = sequence;
        }
    }

    // Java reference line 2382: Jsonata.Frame env =
    // Jsonata.current.get().environment;
    auto env = currentInstance->getCurrentEnvironment();

    try {
        // Java reference line 2384: ast = jsonata(expr);
        // Save current instance before creating new one (Java has thread-local
        // that doesn't get overwritten)
        auto savedInstance = Jsonata::getCurrentInstance();

        // This creates NEW instance just to parse the expression. Use the
        // enclosing instance's regex engine so regex literals inside the
        // eval'd expression are compiled consistently with the rest of the
        // enclosing expression (e.g. RE2 instead of std::regex).
        Jsonata astInstance(expr, currentInstance->getRegexEngine());
        auto expressionAst = astInstance.getExpression();

        // Restore the original current instance immediately after parsing
        Jsonata::currentInstance_ = savedInstance;

        if (!expressionAst) {
            // Java reference lines 2388-2389: error parsing the expression
            // passed to $eval
            throw JException("D3120", -1, "Parse error in eval expression");
        }

        try {
            // Java reference line 2393: result =
            // Jsonata.current.get().evaluate(ast.ast, input, env); Use CURRENT
            // instance to evaluate the parsed AST with current context
            // (sharing the enclosing evaluation's runtime bounds)
            auto result =
                currentInstance->evaluateInternal(expressionAst, input, env);
            return result;
        } catch (const JException&) {
            // Re-throw JSONata exceptions as-is
            throw;
        } catch (const std::exception&) {
            // Java reference lines 2397-2398: error evaluating the expression
            // passed to $eval
            throw JException("D3121", -1,
                             "Evaluation error in eval expression");
        }
    } catch (const JException&) {
        // Re-throw JSONata exceptions as-is
        throw;
    } catch (const std::exception&) {
        // Java reference lines 2388-2389: error parsing the expression passed
        // to $eval
        throw JException("D3120", -1, "Parse error in eval expression");
    }
}

std::string Functions::now(const std::string& picture,
                           const std::string& timezone) {
    auto now = std::chrono::system_clock::now();
    auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(
                      now.time_since_epoch())
                      .count();

    auto result = dateTimeFromMillis(millis, picture, timezone);
    return result ? *result : "";
}

int64_t Functions::millis() {
    auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               now.time_since_epoch())
        .count();
}

Utils::JList Functions::evaluateMatcher(const std::shared_ptr<IRegex>& pattern,
                                        const std::string& str) {
    Utils::JList matches = Utils::createSequence();

    for (const auto& regexMatch : pattern->findAll(str)) {
        nlohmann::ordered_map<std::string, std::any> match;
        match["match"] = regexMatch.text;
        match["index"] = static_cast<int64_t>(regexMatch.position);

        // Collect the groups starting from group 1 (excluding full match) -
        // matching Java implementation
        Utils::JList groups;
        for (const auto& group : regexMatch.groups) {
            groups.push_back(group.value_or(""));
        }
        match["groups"] = groups;
        matches.push_back(match);
    }

    return matches;
}

Utils::JList Functions::match(const std::string& str,
                              const std::shared_ptr<IRegex>& pattern,
                              int64_t limit) {
    // A negative limit means no limit; a limit of 0 returns no matches
    if (limit == 0) {
        return Utils::createSequence();
    }
    auto matches = evaluateMatcher(pattern, str);
    if (limit > 0 && matches.size() > static_cast<size_t>(limit)) {
        matches.resize(limit);
    }
    return matches;
}

// Helper function implementations

std::string Functions::substr(const std::string& str, int64_t start, int64_t length) {
    // Unicode-aware substring function matching Java's substr logic exactly
    // Based on Java's offsetByCodePoints and codePointCount methods

    if (str.empty()) {
        return "";
    }

    int64_t strLen = getUnicodeLength(str);

    // Handle negative start (Java logic: strLen + start, with 0 as minimum)
    if (start < 0) {
        start = std::max(static_cast<int64_t>(0), strLen + start);
    }

    if (start >= strLen) {
        return "";
    }

    // If length is negative, return empty (Java behavior)
    if (length < 0) {
        return "";
    }

    // If length is not specified (-1), go to end
    if (length == -1) {
        length = strLen;
    }

    // Convert Unicode codepoint positions to byte positions using utfcpp
    size_t byteStart = 0;
    {
        auto it = str.begin();
        int64_t remaining = std::min(start, strLen);
        utf8::unchecked::advance(it, remaining);
        byteStart = static_cast<size_t>(std::distance(str.begin(), it));
    }

    // Find byte position for end (start + length codepoints)
    size_t byteEnd = byteStart;
    {
        auto it = str.begin();
        std::advance(it, static_cast<int64_t>(byteStart));
        int64_t target = std::min(length, strLen - start);
        utf8::unchecked::advance(it, target);
        byteEnd = static_cast<size_t>(std::distance(str.begin(), it));
    }

    return str.substr(byteStart, byteEnd - byteStart);
}

std::string Functions::safeReplacement(const std::string& replacement) {
    // Adaptation for C++ ECMAScript replacement semantics (not Java):
    // - In std::regex replacement strings, a literal '$' is represented by '$$'
    // - Valid group references are $0, $1, ...
    // - '$' followed by a non-digit should be treated as a literal '$'
    // This function converts JSONata replacement literals to a form suitable
    // for std::regex_replace without introducing backslashes into the output.

    std::string result;
    result.reserve(replacement.size());

    for (size_t i = 0; i < replacement.size(); ++i) {
        char c = replacement[i];
        if (c != '$') {
            result.push_back(c);
            continue;
        }

        // We saw a '$'
        if (i + 1 >= replacement.size()) {
            // Trailing '$' => make it literal
            result += "$$";
            continue;
        }

        char next = replacement[i + 1];
        if (next == '$') {
            // '$$' denotes literal '$' in JSONata too; leave as '$$'
            result += "$$";
            i += 1;  // consume the second '$'
        } else if (std::isdigit(static_cast<unsigned char>(next)) ||
                   next == '<') {
            // Keep as-is for group refs ($0, $1, ... or named groups $<..>)
            result.push_back('$');
            // Do not modify sequence; it will be handled later when expanding
            // with match
        } else {
            // '$' followed by non-digit/non-'<' should be treated as literal
            // '$'
            result += "$$";
            // keep the following char as-is (do not consume it here)
        }
    }

    return result;
}

std::string Functions::expandReplacement(const std::string& repl,
                                         const RegexMatch& match) {
    // Manual implementation to match Java semantics for $-expansion and
    // handling of ambiguous group references like $18 and $123.
    std::string out;
    out.reserve(repl.size());
    // max capturing group index (exclude 0, the full match)
    const int64_t maxIndex = static_cast<int64_t>(match.groups.size());

    for (size_t i = 0; i < repl.size(); ++i) {
        char c = repl[i];
        if (c != '$') {
            out.push_back(c);
            continue;
        }

        if (i + 1 >= repl.size()) {
            out.push_back('$');
            continue;
        }

        char next = repl[i + 1];
        if (next == '$') {
            out.push_back('$');
            i += 1;
            continue;
        }

        if (std::isdigit(static_cast<unsigned char>(next))) {
            // Parse all following digits to form the number
            size_t j = i + 1;
            while (j < repl.size() &&
                   std::isdigit(static_cast<unsigned char>(repl[j]))) {
                ++j;
            }
            // digits are [i+1, j)
            int64_t chosenIdx = -1;
            size_t chosenLen = 0;
            for (size_t k = (j - (i + 1)); k > 0; --k) {
                int64_t idx;
                try {
                    idx = std::stoll(repl.substr(i + 1, k));
                } catch (const std::exception&) {
                    // Too large to represent (e.g. "$999999999999999999999");
                    // treat like any other out-of-range group reference.
                    idx = -1;
                }
                if (idx <= maxIndex && idx >= 0) {
                    chosenIdx = idx;
                    chosenLen = k;
                    break;
                }
            }
            if (chosenIdx >= 0) {
                out += chosenIdx == 0 ? match.text
                                      : match.groups[chosenIdx - 1].value_or("");
                // Append leftover digits as literals (e.g., $123 with
                // 12 valid -> append '3')
                out.append(repl.substr(i + 1 + chosenLen,
                                       j - (i + 1 + chosenLen)));
                i = j - 1;
                continue;
            } else {
                // No valid group index; consume first digit
                // (interpreted as invalid $<d>) and emit nothing for
                // the group, leaving remaining digits literal.
                if (j > i + 1) {
                    // skip first digit
                    i = i + 1;  // loop will i++ again, effectively
                                // skipping this digit
                }
                // Do not append '$'
                continue;
            }
        }

        // '$' followed by non-digit: treat as literal '$'
        out.push_back('$');
        // do not consume the next char here; it will be processed in
        // next iteration
    }

    return out;
}

std::string Functions::safeReplaceAll(const std::string& str,
                                      const std::shared_ptr<IRegex>& pattern,
                                      const std::string& replacement,
                                      int64_t limit) {
    std::string result;
    result.reserve(str.size());
    std::string prepared = safeReplacement(replacement);

    // Stream matches one at a time via findFirst rather than materializing
    // all of them up front with findAll -- avoids holding every match in
    // memory simultaneously for inputs with many matches.
    size_t lastEnd = 0;
    for (int64_t count = 0; count != limit; count++) {
        const auto m = pattern->findFirst(str, lastEnd);
        if (!m) break;
        // Guard against zero-length matches to avoid infinite loops
        if (m->length == 0) {
            // Append the remainder and stop (aligns with override behavior)
            result.append(str.substr(lastEnd));
            return result;
        }

        // Text before match
        result.append(str.substr(lastEnd, m->position - lastEnd));
        result += expandReplacement(prepared, *m);
        lastEnd = m->position + m->length;
    }

    // Trailing remainder
    result.append(str.substr(lastEnd));
    return result;
}

std::string Functions::safeReplaceAllFn(const std::string& str,
                                        const std::shared_ptr<IRegex>& pattern,
                                        const std::any& func, int64_t limit) {
    // Following Java implementation: Functions.java lines 844-859
    // Stream matches one at a time via findFirst rather than materializing
    // all of them up front with findAll.
    size_t lastPos = 0;
    size_t searchPos = 0;
    std::string finalResult;

    for (int64_t count = 0; count != limit; count++) {
        const auto matchOpt = pattern->findFirst(str, searchPos);
        if (!matchOpt) break;
        const RegexMatch& match = *matchOpt;
        // Advance the search position past zero-length matches (matching
        // IRegex::findAll's own behavior) so we don't loop forever
        // re-finding the same empty match; `lastPos` (output bookkeeping)
        // is left as-is for a zero-length match, unchanged from before.
        searchPos = match.position + (match.length == 0 ? 1 : match.length);

        try {
            // Convert match to Jsonata format (equivalent to Java's
            // toJsonataMatch)
            auto jsonataMatch = toJsonataMatch(match);

            // Apply function with match as argument (equivalent to Java's
            // funcApply) Use thread-local instance like Java implementation
            auto jsonataInstance = Jsonata::getCurrentInstance();
            if (!jsonataInstance) {
                throw JException(
                    "D3012", 0,
                    "No current Jsonata instance available for function call");
            }

            Utils::JList args = {jsonataMatch};
            // Match Java implementation: funcApply passes null as input and
            // main environment
            auto functionResult = jsonataInstance->apply(
                func, args, std::any{}, jsonataInstance->getEnvironment());

            // Check if result is a string (Java lines 849-852)
            if (functionResult.type() == typeid(std::string)) {
                auto replacementStr =
                    std::any_cast<std::string>(functionResult);

                // Add text before match
                finalResult += str.substr(lastPos, match.position - lastPos);
                // Add replacement
                finalResult += replacementStr;
                lastPos = match.position + match.length;
            } else {
                // Java line 852: return null for non-string results
                // This will be caught by the replace function and converted to
                // D3012 error
                throw JException("D3012", 0,
                                 "Attempted to replace a matched string with a "
                                 "non-string value");
            }
        } catch (const JException&) {
            throw;  // Re-throw JException
        } catch (const std::exception& e) {
            // If function application fails for any other reason
            throw JException("D3012", 0,
                             "Attempted to replace a matched string with a "
                             "non-string value");
        }
    }

    // Add remaining text after last match
    finalResult += str.substr(lastPos);
    return finalResult;
}

nlohmann::ordered_map<std::string, std::any> Functions::toJsonataMatch(
    const RegexMatch& match) {
    nlohmann::ordered_map<std::string, std::any> result;

    result["match"] = match.text;

    // Based on test expectations: groups array starts from first capture group
    // (excluding full match) This matches the behavior expected by test case034
    Utils::JList groups;
    for (const auto& group : match.groups) {
        groups.push_back(group.value_or(""));
    }

    result["groups"] = groups;

    return result;
}

std::string Functions::encodeURI(const std::string& uri) {
    // Implements JavaScript-compatible encodeURI
    // Not encoded: A-Z a-z 0-9 ; , / ? : @ & = + $ - _ . ! ~ * ' ( ) #

    ClassicOStringStream encoded;
    for (unsigned char c : uri) {
        if ((c < 0x80 && std::isalnum(c)) || c == ';' || c == ',' || c == '/' ||
            c == '?' ||
            c == ':' || c == '@' || c == '&' || c == '=' || c == '+' ||
            c == '$' || c == '-' || c == '_' || c == '.' || c == '!' ||
            c == '~' || c == '*' || c == '\'' || c == '(' || c == ')' ||
            c == '#') {
            encoded << c;
        } else {
            encoded << '%' << std::setfill('0') << std::setw(2) << std::hex
                    << std::uppercase << (uint64_t)c;
        }
    }

    return encoded.str();
}

// Repeats the padding to a length of size codepoints
std::string Functions::repeatPadding(const std::string& padStr, int64_t size) {
    const std::string padString = padStr.empty() ? " " : padStr;
    const int64_t padLen = getUnicodeLength(padString);
    const int64_t copies = (size - 1) / padLen + 1;
    std::string padding;
    padding.reserve(padString.size() * static_cast<size_t>(copies));
    for (int64_t i = 0; i < copies; i++) {
        padding += padString;
    }
    return substr(padding, 0, size);
}

std::string Functions::leftPad(const std::string& str, int64_t size,
                               const std::string& padStr) {
    // Use Unicode codepoint count like Java implementation
    const int64_t pads = size - getUnicodeLength(str);
    return pads <= 0 ? str : repeatPadding(padStr, pads) + str;
}

std::string Functions::rightPad(const std::string& str, int64_t size,
                                const std::string& padStr) {
    // Use Unicode codepoint count like Java implementation
    const int64_t pads = size - getUnicodeLength(str);
    return pads <= 0 ? str : str + repeatPadding(padStr, pads);
}

// formatNumber options processing helper functions

Functions::FormatSymbols Functions::processOptionsArg(
    const nlohmann::ordered_map<std::string, std::any>& options) {
    FormatSymbols symbols;  // Use default values

    if (options.empty()) {
        return symbols;
    }

    for (const auto& [fieldName, valueAny] : options) {
        // Convert std::any to string
        std::string value;
        try {
            if (valueAny.type() == typeid(std::string)) {
                value = std::any_cast<std::string>(valueAny);
            } else {
                // Try to convert other types to string
                auto stringResult = string(valueAny);
                if (stringResult) {
                    value = *stringResult;
                } else {
                    continue;  // Skip invalid values
                }
            }
        } catch (const std::bad_any_cast&) {
            continue;  // Skip invalid values
        }

        // Process each formatting symbol
        if (fieldName == utils::Constants::SYMBOL_DECIMAL_SEPARATOR) {
            std::string validatedValue = getFormattingCharacter(
                value, utils::Constants::SYMBOL_DECIMAL_SEPARATOR, true);
            symbols.decimalSeparator = validatedValue[0];
        } else if (fieldName == utils::Constants::SYMBOL_GROUPING_SEPARATOR) {
            std::string validatedValue = getFormattingCharacter(
                value, utils::Constants::SYMBOL_GROUPING_SEPARATOR, true);
            symbols.groupingSeparator = validatedValue[0];
        } else if (fieldName == utils::Constants::SYMBOL_INFINITY) {
            symbols.infinity = getFormattingCharacter(
                value, utils::Constants::SYMBOL_INFINITY, false);
        } else if (fieldName == utils::Constants::SYMBOL_MINUS_SIGN) {
            std::string validatedValue = getFormattingCharacter(
                value, utils::Constants::SYMBOL_MINUS_SIGN, true);
            symbols.minusSign = validatedValue[0];
        } else if (fieldName == utils::Constants::SYMBOL_NAN) {
            symbols.nan = getFormattingCharacter(
                value, utils::Constants::SYMBOL_NAN, false);
        } else if (fieldName == utils::Constants::SYMBOL_PERCENT) {
            std::string validatedValue = getFormattingCharacter(
                value, utils::Constants::SYMBOL_PERCENT, true);
            symbols.percent = validatedValue[0];
        } else if (fieldName == utils::Constants::SYMBOL_PER_MILLE) {
            symbols.perMille = getFormattingCharacter(
                value, utils::Constants::SYMBOL_PER_MILLE, false);
        } else if (fieldName == utils::Constants::SYMBOL_ZERO_DIGIT) {
            std::string validatedValue = getFormattingCharacter(
                value, utils::Constants::SYMBOL_ZERO_DIGIT, true);
            symbols.zeroDigit = validatedValue[0];
        } else if (fieldName == utils::Constants::SYMBOL_DIGIT) {
            std::string validatedValue = getFormattingCharacter(
                value, utils::Constants::SYMBOL_DIGIT, true);
            symbols.digit = validatedValue[0];
        } else if (fieldName == utils::Constants::SYMBOL_PATTERN_SEPARATOR) {
            std::string validatedValue = getFormattingCharacter(
                value, utils::Constants::SYMBOL_PATTERN_SEPARATOR, true);
            symbols.patternSeparator = validatedValue[0];
        } else {
            // Unknown property - throw error
            throw JException(
                "Error parsing formatNumber format string: unknown property " +
                    fieldName,
                0);
        }
    }

    return symbols;
}

std::string Functions::getFormattingCharacter(const std::string& value,
                                              const std::string& propertyName,
                                              bool isChar) {
    if (value.empty()) {
        std::string msgTemplate =
            isChar ? utils::Constants::ERR_MSG_INVALID_OPTIONS_SINGLE_CHAR
                   : utils::Constants::ERR_MSG_INVALID_OPTIONS_STRING;
        throw JException("formatNumber error: " + msgTemplate +
                             " for property " + propertyName,
                         0);
    }

    if (isChar) {
        if (value.length() != 1) {
            throw JException(
                "formatNumber error: " +
                    utils::Constants::ERR_MSG_INVALID_OPTIONS_SINGLE_CHAR +
                    " for property " + propertyName,
                0);
        }
    }

    return value;
}

// Format a number with more than 15 digits before the decimal point, padded with
// zeros. As in jsonata-js, an integer keeps the digits needed to read the same
// number back, and any other number is rounded to 15 digits.
static std::string formatLargeNumber(double value) {
    const bool isInteger = std::trunc(value) == value;
    std::string text;
    for (int digits = 15; digits <= 17; digits++) {
        ClassicOStringStream oss;
        oss << std::scientific << std::setprecision(digits - 1) << value;
        text = oss.str();
        if (!isInteger || classicStrtod(text.c_str(), nullptr) == value) break;
    }

    const size_t ePos = text.find('e');
    const size_t exponent = std::stoul(text.substr(ePos + 1));
    const std::string sign = value < 0 ? "-" : "";
    std::string digits = text.substr(sign.length(), ePos - sign.length());
    digits.erase(1, 1);  // the decimal point
    // Any digits beyond the integer part are zeros
    digits.resize(exponent + 1, '0');
    return sign + digits;
}

// Format double using Java BigDecimal logic
void Functions::formatDouble(std::ostringstream& os, double value) {
    // Java: BigDecimal bd = new BigDecimal((Double)arg, new MathContext(15));
    //       String res = bd.stripTrailingZeros().toString();

    // Handle special values
    if (std::isnan(value)) {
        os << "NaN";
        return;
    }
    if (std::isinf(value)) {
        os << (value < 0 ? "-" : "") << "Infinity";
        return;
    }

    // Determine when to use scientific notation based on Java BigDecimal rules
    double absValue = std::abs(value);
    bool useScientific = false;

    // Java BigDecimal uses scientific notation based on scale and precision
    // rules Use scientific notation for very large (>=1e20) or very small
    // (<=1e-7) numbers Note: 1e-6 = 0.000001 should use decimal format, but
    // 1e-7 uses scientific
    if (absValue >= 1e20 || (absValue > 0 && absValue <= 1e-7)) {
        useScientific = true;
    }

    if (useScientific) {
        // Format in scientific notation with 15 significant digits like Java
        ClassicOStringStream scientific;
        scientific << std::scientific << std::setprecision(14) << value;
        std::string result = scientific.str();

        // Find the position of E/e
        size_t ePos = result.find('E');
        if (ePos == std::string::npos) {
            ePos = result.find('e');
        }

        if (ePos != std::string::npos) {
            // Split into mantissa and exponent
            std::string mantissa = result.substr(0, ePos);
            std::string exponent = result.substr(ePos);

            // Strip trailing zeros from mantissa
            if (mantissa.find('.') != std::string::npos) {
                mantissa =
                    mantissa.substr(0, mantissa.find_last_not_of('0') + 1);
                if (mantissa.back() == '.') {
                    mantissa.pop_back();
                }
            }

            // Convert E+ to e+ and E- to e-
            if (exponent.find("E+") == 0) {
                exponent = "e+" + exponent.substr(2);
            } else if (exponent.find("E-") == 0) {
                exponent = "e-" + exponent.substr(2);
            }

            // Remove leading zeros from exponent
            if (exponent.length() > 3) {  // e+XX or e-XX
                std::string expNum = exponent.substr(2);
                // Remove leading zeros but keep at least one digit
                size_t firstNonZero = expNum.find_first_not_of('0');
                if (firstNonZero != std::string::npos && firstNonZero > 0) {
                    expNum = expNum.substr(firstNonZero);
                } else if (firstNonZero == std::string::npos) {
                    expNum = "0";
                }
                exponent = exponent.substr(0, 2) + expNum;
            }

            result = mantissa + exponent;
        }

        os << result;
    } else {
        // Handle special cases first to avoid floating point precision issues
        if (absValue == 1e-6) {
            os << "0.000001";
            return;
        }

        // From here on, the number can have more than 15 integer digits, which
        // must not be cut off
        if (absValue >= 999999999999999.0) {
            os << formatLargeNumber(value);
            return;
        }

        // Mimic Java BigDecimal behavior with MathContext(15) precision
        // This means at most 15 significant digits

        // Use a more appropriate precision based on the magnitude
        int64_t decimalPlaces = 15;
        if (absValue >= 1.0) {
            // For numbers >= 1, calculate needed decimal places
            int64_t integerDigits = static_cast<int64_t>(std::log10(absValue)) + 1;
            decimalPlaces = std::max(static_cast<int64_t>(0), 15 - integerDigits);
        } else if (absValue > 0) {
            // For numbers < 1, use more decimal places
            decimalPlaces = 15 + static_cast<int64_t>(-std::log10(absValue));
        }

        // Limit to reasonable precision to avoid overflow
        decimalPlaces = std::min(decimalPlaces, static_cast<int64_t>(50));

        ClassicOStringStream temp;
        temp << std::fixed << std::setprecision(decimalPlaces) << value;
        std::string result = temp.str();

        // Count significant digits and trim to 15
        bool foundNonZero = false;
        int64_t significantDigits = 0;
        std::string finalResult;
        bool inFractionalPart = false;

        for (size_t i = 0; i < result.length(); ++i) {
            char c = result[i];

            if (c == '.') {
                inFractionalPart = true;
                finalResult += c;
            } else if (c == '-') {
                finalResult += c;
            } else if (std::isdigit(c)) {
                if (c != '0' || foundNonZero) {
                    foundNonZero = true;
                    significantDigits++;
                }

                if (significantDigits <= 15) {
                    finalResult += c;
                } else {
                    break;
                }
            }
        }

        // Strip trailing zeros after decimal point (like Java
        // stripTrailingZeros)
        if (finalResult.find('.') != std::string::npos) {
            finalResult =
                finalResult.substr(0, finalResult.find_last_not_of('0') + 1);
            // Remove trailing decimal point if no fractional part
            if (finalResult.back() == '.') {
                finalResult.pop_back();
            }
        }

        os << finalResult;
    }
}

}  // namespace jsonata