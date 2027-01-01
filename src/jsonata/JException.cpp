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
#include "jsonata/JException.h"

#include <iomanip>
#include <nlohmann/json.hpp>
#include <regex>
#include <sstream>
#include "ClassicLocale.h"

namespace jsonata {

// Complete errorCodes map ported from Jsonata.java
std::unordered_map<std::string, std::string> errorCodes = {
    // S0xxx - syntax errors (0xxx -  parser)
    {"S0101", "String literal must be terminated by a matching quote"},
    {"S0102", "Number out of range: {{token}}"},
    {"S0103", "Unsupported escape sequence: \\{{token}}"},
    {"S0104", "The escape sequence \\u must be followed by 4 hex digits"},
    {"S0105", "Quoted property name must be terminated with a backquote (`)"},
    {"S0106", "Comment has no closing tag"},
    {"S0201", "Syntax error: {{token}}"},
    {"S0202", "Expected {{value}}, got {{token}}"},
    {"S0203", "Expected {{value}} before end of expression"},
    {"S0204", "Unknown operator: {{token}}"},
    {"S0205", "Unexpected token: {{token}}"},
    {"S0206", "Unknown expression type: {{token}}"},
    {"S0207", "Unexpected end of expression"},
    {"S0208",
     "Parameter {{value}} of Object definition must be a variable name (start "
     "with $)"},
    {"S0209", "A predicate cannot follow a grouping expression in a step"},
    {"S0210", "Each step can only have one grouping expression"},
    {"S0211", "The symbol {{token}} cannot be used as a unary operator"},
    {"S0212", "The left side of := must be a variable name (start with $)"},
    {"S0213",
     "The literal value {{value}} cannot be used as a step within a path "
     "expression"},
    {"S0214",
     "The right side of {{token}} must be a variable name (start with $)"},
    {"S0215",
     "A context variable binding must precede any predicates on a step"},
    {"S0216",
     "A context variable binding must precede the \"order-by\" clause on a "
     "step"},
    {"S0217",
     "The object representing the \"parent\" cannot be derived from this "
     "expression"},
    {"S0301", "Empty regular expressions are not allowed"},
    {"S0302", "No terminating / in regular expression"},
    {"S0401", "Type parameters can only be applied to functions and arrays"},
    {"S0402", "Choice groups containing parameterized types are not supported"},
    {"S0500", "Attempted to evaluate an expression containing syntax error(s)"},

    // T0xxx - type errors (1xxx - evaluator)
    {"T0410",
     "Argument {{index}} of Object {{token}} does not match Object signature"},
    {"T0411",
     "Context value is not a compatible type with argument {{index}} of Object "
     "{{token}}"},
    {"T0412",
     "Argument {{index}} of Object {{token}} must be an array of {{type}}"},
    {"T1003",
     "Key in object structure must evaluate to a string; got: {{value}}"},
    {"T1005", "Attempted to invoke a non-function. Did you mean ${{{token}}}?"},
    {"T1006", "Attempted to invoke a non-function"},
    {"T1007",
     "Attempted to partially apply a non-function. Did you mean ${{{token}}}?"},
    {"T1008", "Attempted to partially apply a non-function"},
    {"T1010",
     "The matcher Object argument passed to Object {{token}} does not return "
     "the correct object structure"},
    {"T2001",
     "The left side of the {{token}} operator must evaluate to a number"},
    {"T2002",
     "The right side of the {{token}} operator must evaluate to a number"},
    {"T2003",
     "The left side of the range operator (..) must evaluate to an integer"},
    {"T2004",
     "The right side of the range operator (..) must evaluate to an integer"},
    {"T2005",
     "The left side of := must be a variable name (start with $)"},  // defunct
                                                                     // -
                                                                     // replaced
                                                                     // by S0212
                                                                     // parser
                                                                     // error
    {"T2006",
     "The right side of the Object application operator ~> must be a function"},
    {"T2007",
     "Type mismatch when comparing values {{value}} and {{value2}} in order-by "
     "clause"},
    {"T2008",
     "The expressions within an order-by clause must evaluate to numeric or "
     "string values"},
    {"T2009",
     "The values {{value}} and {{value2}} either side of operator {{token}} "
     "must be of the same data type"},
    {"T2010",
     "The expressions either side of operator {{token}} must evaluate to "
     "numeric or string values"},
    {"T2011",
     "The insert/update clause of the transform expression must evaluate to an "
     "object: {{value}}"},
    {"T2012",
     "The delete clause of the transform expression must evaluate to a string "
     "or array of strings: {{value}}"},
    {"T2013",
     "The transform expression clones the input object using the $clone() "
     "function.  This has been overridden in the current scope by a "
     "non-function."},

    // D0xxx - dynamic errors (2xxx - operators, 3xxx - functions)
    {"D1001", "Number out of range: {{value}}"},
    {"D1002", "Cannot negate a non-numeric value: {{value}}"},
    {"D1004", "Regular expression matches zero length string"},
    {"D1009", "Multiple key definitions evaluate to same key: {{value}}"},
    {"D1011",
     "Stack overflow. Check for non-terminating recursive function.  "
     "Consider rewriting as tail-recursive"},
    {"D1012", "Evaluation timeout after {{value}} milliseconds. Check for infinite loop"},
    {"D2005",
     "The left side of := must be a variable name (start with $)"},  // defunct
                                                                     // -
                                                                     // replaced
                                                                     // by S0212
                                                                     // parser
                                                                     // error
    {"D2014",
     "The size of the sequence allocated by the range operator (..) must not "
     "exceed 1e7.  Attempted to allocate {{value}}."},
    {"D2015", "The maximum sequence length of {{value}} was exceeded."},
    {"D3001", "Attempting to invoke string Object on Infinity or NaN"},
    {"D3010", "Second argument of replace Object cannot be an empty string"},
    {"D3011",
     "Fourth argument of replace Object must evaluate to a positive number"},
    {"D3012", "Attempted to replace a matched string with a non-string value"},
    {"D3020",
     "Third argument of split Object must evaluate to a positive number"},
    {"D3030", "Unable to cast value to a number: {{value}}"},
    {"D3040",
     "Third argument of match Object must evaluate to a positive number"},
    {"D3050",
     "The second argument of reduce Object must be a Object with at least two "
     "arguments"},
    {"D3060",
     "The sqrt Object cannot be applied to a negative number: {{value}}"},
    {"D3061",
     "The power Object has resulted in a value that cannot be represented as a "
     "JSON number: base={{value}}, exponent={{exp}}"},
    {"D3070",
     "The single argument form of the sort Object can only be applied to an "
     "array of strings or an array of numbers.  Use the second argument to "
     "specify a comparison function"},
    {"D3080",
     "The picture string must only contain a maximum of two sub-pictures"},
    {"D3081",
     "The sub-picture must not contain more than one instance of the "
     "\"decimal-separator\" character"},
    {"D3082",
     "The sub-picture must not contain more than one instance of the "
     "\"percent\" character"},
    {"D3083",
     "The sub-picture must not contain more than one instance of the "
     "\"per-mille\" character"},
    {"D3084",
     "The sub-picture must not contain both a \"percent\" and a \"per-mille\" "
     "character"},
    {"D3085",
     "The mantissa part of a sub-picture must contain at least one character "
     "that is either an \"optional digit character\" or a member of the "
     "\"decimal digit family\""},
    {"D3086",
     "The sub-picture must not contain a passive character that is preceded by "
     "an active character and that is followed by another active character"},
    {"D3087",
     "The sub-picture must not contain a \"grouping-separator\" character that "
     "appears adjacent to a \"decimal-separator\" character"},
    {"D3088",
     "The sub-picture must not contain a \"grouping-separator\" at the end of "
     "the integer part"},
    {"D3089",
     "The sub-picture must not contain two adjacent instances of the "
     "\"grouping-separator\" character"},
    {"D3090",
     "The integer part of the sub-picture must not contain a member of the "
     "\"decimal digit family\" that is followed by an instance of the "
     "\"optional digit character\""},
    {"D3091",
     "The fractional part of the sub-picture must not contain an instance of "
     "the \"optional digit character\" that is followed by a member of the "
     "\"decimal digit family\""},
    {"D3092",
     "A sub-picture that contains a \"percent\" or \"per-mille\" character "
     "must not contain a character treated as an \"exponent-separator\""},
    {"D3093",
     "The exponent part of the sub-picture must comprise only of one or more "
     "characters that are members of the \"decimal digit family\""},
    {"D3100",
     "The radix of the formatBase Object must be between 2 and 36.  It was "
     "given {{value}}"},
    {"D3110",
     "The argument of the toMillis Object must be an ISO 8601 formatted "
     "timestamp. Given {{value}}"},
    {"D3120", "Syntax error in expression passed to Object eval: {{value}}"},
    {"D3121",
     "Dynamic error evaluating the expression passed to Object eval: "
     "{{value}}"},
    {"D3130",
     "Formatting or parsing an integer as a sequence starting with {{value}} "
     "is not supported by this implementation"},
    {"D3131",
     "In a decimal digit pattern, all digits must be from the same decimal "
     "group"},
    {"D3132",
     "Unknown component specifier {{value}} in date/time picture string"},
    {"D3133",
     "The \"name\" modifier can only be applied to months and days in the "
     "date/time picture string, not {{value}}"},
    {"D3134",
     "The timezone integer format specifier cannot have more than four digits"},
    {"D3135", "No matching closing bracket \"]\" in date/time picture string"},
    {"D3136",
     "The date/time picture string is missing specifiers required to parse the "
     "timestamp"},
    {"D3137", "{{{message}}}"},
    {"D3138",
     "The $single() Object expected exactly 1 matching result.  Instead it "
     "matched more."},
    {"D3139",
     "The $single() Object expected exactly 1 matching result.  Instead it "
     "matched 0."},
    {"D3140", "Malformed URL passed to ${{{functionName}}}(): {{value}}"},
    {"D3141", "{{{message}}}"},
    {"D3142",
     "A width modifier in a date/time picture string cannot be greater than "
     "100: {{value}}"}};

namespace {

// Renders a message argument the way it appears in an error message
std::string argToString(const std::any& arg) {
    if (!arg.has_value()) {
        return "null";
    }
    const std::type_info& type = arg.type();
    if (type == typeid(std::string)) {
        return std::any_cast<std::string>(arg);
    }
    if (type == typeid(const char*)) {
        return std::any_cast<const char*>(arg);
    }
    if (type == typeid(double)) {
        ClassicOStringStream oss;
        oss << std::setprecision(15) << std::any_cast<double>(arg);
        return oss.str();
    }
    if (type == typeid(int64_t)) {
        return std::to_string(std::any_cast<int64_t>(arg));
    }
    if (type == typeid(uint64_t)) {
        return std::to_string(std::any_cast<uint64_t>(arg));
    }
    if (type == typeid(int)) {
        return std::to_string(std::any_cast<int>(arg));
    }
    if (type == typeid(bool)) {
        return std::any_cast<bool>(arg) ? "true" : "false";
    }
    return "[object]";
}

}  // namespace

JException::JException(const std::string& error)
    : JException(error, -1, std::any{}, std::any{}) {}

JException::JException(const std::string& error, int64_t location)
    : JException(error, location, std::any{}, std::any{}) {}

JException::JException(const std::string& error, int64_t location,
                       const std::any& currentToken)
    : JException(error, location, currentToken, std::any{}) {}

JException::JException(const std::string& error, int64_t location,
                       const std::any& currentToken, const std::any& expected)
    : JException(error, location, currentToken, expected, std::any{}) {}

JException::JException(const std::string& error, int64_t location,
                       const std::any& currentToken, const std::any& expected,
                       const std::any& extra)
    : std::runtime_error(generateMessage(
          error, location, {currentToken, expected, extra}, false)),
      error_(error),
      location_(location),
      current_(Utils::withoutObjectIds(currentToken)),
      expected_(Utils::withoutObjectIds(expected)),
      extra_(Utils::withoutObjectIds(extra)) {}

JException::JException(const std::exception& cause, const std::string& error,
                       int64_t location, const std::any& currentToken,
                       const std::any& expected)
    : std::runtime_error(
          generateMessage(error, location, {currentToken, expected}, false)),
      error_(error),
      location_(location),
      current_(Utils::withoutObjectIds(currentToken)),
      expected_(Utils::withoutObjectIds(expected)) {
    // Note: C++ doesn't have built-in exception chaining like Java, but we can
    // mention the cause in the message
}

const std::string& JException::getError() const { return error_; }

int64_t JException::getLocation() const { return location_; }

const std::any& JException::getCurrent() const { return current_; }

const std::any& JException::getExpected() const { return expected_; }

const std::any& JException::getExtra() const { return extra_; }

std::string JException::getDetailedErrorMessage() const {
    return msg(error_, location_, current_, expected_, extra_, true);
}

std::string JException::msg(const std::string& error, int64_t location,
                            const std::any& arg1, const std::any& arg2) {
    return msg(error, location, arg1, arg2, false);
}

std::string JException::msg(const std::string& error, int64_t location,
                            const std::any& arg1, const std::any& arg2,
                            bool details) {
    return generateMessage(error, location, {arg1, arg2}, details);
}

std::string JException::msg(const std::string& error, int64_t location,
                            const std::any& arg1, const std::any& arg2,
                            const std::any& arg3, bool details) {
    return generateMessage(error, location, {arg1, arg2, arg3}, details);
}

std::string JException::generateMessage(const std::string& error,
                                        int64_t location,
                                        const std::vector<std::any>& args,
                                        bool details) {
    auto it = errorCodes.find(error);
    if (it == errorCodes.end()) {
        // Unknown error code fallback
        ClassicOStringStream oss;
        oss << "JSONataException " << error;
        if (details) {
            oss << " {code=unknown position=" << location
                << " arg1=" << (args.size() > 0 ? argToString(args[0]) : "null")
                << " arg2=" << (args.size() > 1 ? argToString(args[1]) : "null")
                << "}";
        }
        return oss.str();
    }

    const std::string& message = it->second;

    if (message == "{{{message}}}") {
        if (!args.empty() && args[0].has_value() &&
            args[0].type() == typeid(std::string)) {
            return std::any_cast<std::string>(args[0]);
        }
        return message;
    }

    // Replace each {{var}} or {{{var}}} with the next argument, in order.
    // Like jsonata-js, a placeholder with no argument reads "undefined" (e.g. a
    // signature error for a function that wasn't called by name).
    std::string formatted;
    try {
        static const std::regex placeholder(
            R"(\{\{\{\w+\}\}\}|\{\{\w+\}\})");
        size_t next = 0;
        size_t last = 0;
        for (std::sregex_iterator m(message.begin(), message.end(), placeholder),
             end;
             m != end; ++m) {
            formatted.append(message, last, m->position() - last);
            if (next < args.size() && args[next].has_value()) {
                formatted += argToString(args[next]);
            } else {
                formatted += "undefined";
            }
            next++;
            last = m->position() + m->length();
        }
        formatted.append(message, last, std::string::npos);
    } catch (...) {
        // Ignore formatting errors
        formatted = message;
    }

    if (details) {
        ClassicOStringStream oss;
        oss << formatted << " {code=" << error;
        if (location >= 0) {
            oss << " position=" << location;
        }
        oss << "}";
        formatted = oss.str();
    }

    return formatted;
}

}  // namespace jsonata
