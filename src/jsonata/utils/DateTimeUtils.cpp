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
#include "jsonata/utils/DateTimeUtils.h"

#include <utf8.h>

#include <algorithm>
#include <cmath>
#include <ctime>
#include <jsonata/Utils.h>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numeric>
#include <regex>
#include <sstream>
#include <stack>
#include <unordered_set>

#include "jsonata/JException.h"
#include "jsonata/utils/Constants.h"

namespace jsonata {
namespace utils {

// Static data initialization
const std::vector<std::string> DateTimeUtils::few = {
    "Zero",    "One",     "Two",       "Three",    "Four",
    "Five",    "Six",     "Seven",     "Eight",    "Nine",
    "Ten",     "Eleven",  "Twelve",    "Thirteen", "Fourteen",
    "Fifteen", "Sixteen", "Seventeen", "Eighteen", "Nineteen"};

const std::vector<std::string> DateTimeUtils::ordinals = {
    "Zeroth",    "First",     "Second",      "Third",      "Fourth",
    "Fifth",     "Sixth",     "Seventh",     "Eighth",     "Ninth",
    "Tenth",     "Eleventh",  "Twelfth",     "Thirteenth", "Fourteenth",
    "Fifteenth", "Sixteenth", "Seventeenth", "Eighteenth", "Nineteenth"};

const std::vector<std::string> DateTimeUtils::decades = {
    "Twenty",  "Thirty", "Forty",  "Fifty",  "Sixty",
    "Seventy", "Eighty", "Ninety", "Hundred"};

const std::vector<std::string> DateTimeUtils::magnitudes = {
    "Thousand", "Million", "Billion", "Trillion"};

const std::vector<std::string> DateTimeUtils::days = {
    "",         "Monday", "Tuesday",  "Wednesday",
    "Thursday", "Friday", "Saturday", "Sunday"};

const std::vector<std::string> DateTimeUtils::months = {
    "January", "February", "March",     "April",   "May",      "June",
    "July",    "August",   "September", "October", "November", "December"};

const std::vector<DateTimeUtils::RomanNumeral> DateTimeUtils::romanNumerals = {
    RomanNumeral(1000, "m"), RomanNumeral(900, "cm"), RomanNumeral(500, "d"),
    RomanNumeral(400, "cd"), RomanNumeral(100, "c"),  RomanNumeral(90, "xc"),
    RomanNumeral(50, "l"),   RomanNumeral(40, "xl"),  RomanNumeral(10, "x"),
    RomanNumeral(9, "ix"),   RomanNumeral(5, "v"),    RomanNumeral(4, "iv"),
    RomanNumeral(1, "i")};

const std::vector<int64_t> DateTimeUtils::decimalGroups = {
    0x30,   0x0660, 0x06F0, 0x07C0, 0x0966, 0x09E6, 0x0A66, 0x0AE6,
    0x0B66, 0x0BE6, 0x0C66, 0x0CE6, 0x0D66, 0x0DE6, 0x0E50, 0x0ED0,
    0x0F20, 0x1040, 0x1090, 0x17E0, 0x1810, 0x1946, 0x19D0, 0x1A80,
    0x1A90, 0x1B50, 0x1BB0, 0x1C40, 0x1C50, 0xA620, 0xA8D0, 0xA900,
    0xA9D0, 0xA9F0, 0xAA50, 0xABF0, 0xFF10};

const std::unordered_map<std::string, int64_t> DateTimeUtils::wordValues =
    DateTimeUtils::createWordValues();
const std::unordered_map<std::string, int64_t> DateTimeUtils::wordValuesLong =
    DateTimeUtils::createWordValuesLong();
const std::unordered_map<std::string, int64_t> DateTimeUtils::romanValues =
    DateTimeUtils::createRomanValues();
const std::unordered_map<std::string, std::string> DateTimeUtils::suffix123 =
    DateTimeUtils::createSuffixMap();
const std::unordered_map<char, std::string>
    DateTimeUtils::defaultPresentationModifiers =
        DateTimeUtils::createDefaultPresentationModifiers();

// Static initialization helpers
std::unordered_map<std::string, int64_t> DateTimeUtils::createWordValues() {
    std::unordered_map<std::string, int64_t> values;
    for (size_t i = 0; i < few.size(); i++) {
        std::string lword = few[i];
        std::transform(lword.begin(), lword.end(), lword.begin(), ::tolower);
        values[lword] = static_cast<int64_t>(i);
    }
    for (size_t i = 0; i < ordinals.size(); i++) {
        std::string lword = ordinals[i];
        std::transform(lword.begin(), lword.end(), lword.begin(), ::tolower);
        values[lword] = static_cast<int64_t>(i);
    }
    for (size_t i = 0; i < decades.size(); i++) {
        std::string lword = decades[i];
        std::transform(lword.begin(), lword.end(), lword.begin(), ::tolower);
        values[lword] = (static_cast<int64_t>(i) + 2) * 10;
        values[lword.substr(0, lword.length() - 1) + "ieth"] = values[lword];
    }
    values["hundredth"] = 100;
    values["hundreth"] = 100;
    for (size_t i = 0; i < magnitudes.size(); i++) {
        std::string lword = magnitudes[i];
        std::transform(lword.begin(), lword.end(), lword.begin(), ::tolower);
        int64_t val = static_cast<int64_t>(std::pow(10, (i + 1) * 3));
        values[lword] = val;
        values[lword + "th"] = val;
    }
    return values;
}

std::unordered_map<std::string, int64_t> DateTimeUtils::createWordValuesLong() {
    std::unordered_map<std::string, int64_t> values;
    for (size_t i = 0; i < few.size(); i++) {
        std::string lword = few[i];
        std::transform(lword.begin(), lword.end(), lword.begin(), ::tolower);
        values[lword] = static_cast<int64_t>(i);
    }
    for (size_t i = 0; i < ordinals.size(); i++) {
        std::string lword = ordinals[i];
        std::transform(lword.begin(), lword.end(), lword.begin(), ::tolower);
        values[lword] = static_cast<int64_t>(i);
    }
    for (size_t i = 0; i < decades.size(); i++) {
        std::string lword = decades[i];
        std::transform(lword.begin(), lword.end(), lword.begin(), ::tolower);
        values[lword] = static_cast<int64_t>((i + 2) * 10);
        values[lword.substr(0, lword.length() - 1) + "ieth"] = values[lword];
    }
    values["hundredth"] = 100L;
    values["hundreth"] = 100L;
    for (size_t i = 0; i < magnitudes.size(); i++) {
        std::string lword = magnitudes[i];
        std::transform(lword.begin(), lword.end(), lword.begin(), ::tolower);
        int64_t val = static_cast<int64_t>(std::pow(10, (i + 1) * 3));
        values[lword] = val;
        values[lword + "th"] = val;
    }
    return values;
}

std::unordered_map<std::string, int64_t> DateTimeUtils::createRomanValues() {
    std::unordered_map<std::string, int64_t> values;
    values["M"] = 1000;
    values["D"] = 500;
    values["C"] = 100;
    values["L"] = 50;
    values["X"] = 10;
    values["V"] = 5;
    values["I"] = 1;
    return values;
}

std::unordered_map<std::string, std::string> DateTimeUtils::createSuffixMap() {
    std::unordered_map<std::string, std::string> suffix;
    suffix["1"] = "st";
    suffix["2"] = "nd";
    suffix["3"] = "rd";
    return suffix;
}

std::unordered_map<char, std::string>
DateTimeUtils::createDefaultPresentationModifiers() {
    std::unordered_map<char, std::string> map;
    map['Y'] = "1";
    map['M'] = "1";
    map['D'] = "1";
    map['d'] = "1";
    map['F'] = "n";
    map['W'] = "1";
    map['w'] = "1";
    map['X'] = "1";
    map['x'] = "1";
    map['H'] = "1";
    map['h'] = "1";
    map['P'] = "n";
    map['m'] = "01";
    map['s'] = "01";
    map['f'] = "1";
    map['Z'] = "01:01";
    map['z'] = "01:01";
    map['C'] = "n";
    map['E'] = "n";
    return map;
}

// Public methods implementation
std::string DateTimeUtils::numberToWords(double value, bool ordinal) {
    return lookup(value, false, ordinal);
}

// Operates on double (matching the JSONata JS reference) so that values beyond
// the int64 range (e.g. $formatInteger(1e46, 'w')) are handled instead of
// overflowing to a negative/garbage index into the word tables.
std::string DateTimeUtils::lookup(double num, bool prev, bool ord) {
    std::string words = "";
    if (num <= 19) {
        size_t idx = static_cast<size_t>(num);
        words = (prev ? " and " : "") + (ord ? ordinals[idx] : few[idx]);
    } else if (num < 100) {
        size_t tens = static_cast<size_t>(std::floor(num / 10));
        int64_t remainder = static_cast<int64_t>(std::fmod(num, 10));
        words = (prev ? " and " : "") + decades[tens - 2];
        if (remainder > 0) {
            words += "-" + lookup(remainder, false, ord);
        } else if (ord) {
            words = words.substr(0, words.length() - 1) + "ieth";
        }
    } else if (num < 1000) {
        size_t hundreds = static_cast<size_t>(std::floor(num / 100));
        double remainder = std::fmod(num, 100);
        words = (prev ? ", " : "") + few[hundreds] + " Hundred";
        if (remainder > 0) {
            words += lookup(remainder, true, ord);
        } else if (ord) {
            words += "th";
        }
    } else {
        int64_t mag = static_cast<int64_t>(std::floor(std::log10(num) / 3));
        if (mag > static_cast<int64_t>(magnitudes.size())) {
            mag = static_cast<int64_t>(magnitudes.size());  // the largest word
        }
        double factor = std::pow(10, static_cast<double>(mag * 3));
        double mant = std::floor(num / factor);
        // Compute the product in its own statement so it is rounded to a double
        // before the subtraction. This matches the JS reference's semantics and
        // prevents the compiler from fusing this into a single full-precision
        // multiply-add (FMA), which would leave a spurious non-zero remainder
        // for large magnitudes such as 1e46.
        double product = mant * factor;
        double remainder = num - product;
        words = (prev ? ", " : "") + lookup(mant, false, false) + " " +
                magnitudes[mag - 1];
        if (remainder > 0) {
            words += lookup(remainder, true, ord);
        } else if (ord) {
            words += "th";
        }
    }
    return words;
}

int64_t DateTimeUtils::wordsToNumber(const std::string& text) {
    std::regex regex(R"(,\s|\sand\s|[\s\-])");
    std::sregex_token_iterator iter(text.begin(), text.end(), regex, -1);
    std::sregex_token_iterator end;

    std::vector<std::string> parts;
    for (; iter != end; ++iter) {
        std::string part = *iter;
        if (!part.empty()) {
            parts.push_back(part);
        }
    }

    std::vector<int64_t> values;
    for (const auto& part : parts) {
        auto it = wordValues.find(part);
        if (it != wordValues.end()) {
            values.push_back(it->second);
        }
    }

    std::stack<int64_t> segs;
    segs.push(0);
    for (int64_t value : values) {
        if (value < 100) {
            int64_t top = segs.top();
            segs.pop();
            if (top >= 1000) {
                segs.push(top);
                top = 0;
            }
            segs.push(top + value);
        } else {
            int64_t top = segs.top();
            segs.pop();
            segs.push(top * value);
        }
    }

    int64_t result = 0;
    while (!segs.empty()) {
        result += segs.top();
        segs.pop();
    }
    return result;
}

std::string DateTimeUtils::decimalToRoman(int64_t value) {
    std::string roman;
    for (const auto& numeral : romanNumerals) {
        for (; value >= numeral.getValue(); value -= numeral.getValue()) {
            roman += numeral.getLetters();
        }
    }
    return roman;
}

int64_t DateTimeUtils::romanToDecimal(const std::string& roman) {
    int64_t decimal = 0;
    int64_t max = 1;
    for (int64_t i = static_cast<int64_t>(roman.length()) - 1; i >= 0; i--) {
        std::string digit = std::string(1, roman[i]);
        auto it = romanValues.find(digit);
        if (it != romanValues.end()) {
            int64_t value = it->second;
            if (value < max) {
                decimal -= value;
            } else {
                max = value;
                decimal += value;
            }
        }
    }
    return decimal;
}

// Operates on double, like the JS reference, for numbers beyond the int64 range
std::string DateTimeUtils::decimalToLetters(double value,
                                            const std::string& aChar) {
    std::string letters;
    while (value > 0 && std::isfinite(value)) {
        letters += static_cast<char>(
            aChar[0] + static_cast<int>(std::fmod(value - 1, 26)));
        value = std::floor((value - 1) / 26);
    }
    std::reverse(letters.begin(), letters.end());
    return letters;
}

int64_t DateTimeUtils::lettersToDecimal(const std::string& letters, char aChar) {
    // Leaves room for adding any char
    constexpr int64_t limit = std::numeric_limits<int64_t>::max() / 26 - 256;
    int64_t decimal = 0;
    for (const char letter : letters) {
        if (decimal > limit || decimal < -limit) {
            throw std::out_of_range("Too many letters: " + letters);
        }
        decimal = decimal * 26 + (letter - aChar + 1);
    }
    return decimal;
}

// Basic formatInteger method (simplified for now)
std::string DateTimeUtils::formatInteger(double value,
                                         const std::string& picture) {
    Format format = analyseIntegerPicture(picture);
    return formatInteger(value, format);
}

// Helper function for padding strings
std::string leftPad(const std::string& str, int64_t length,
                    const std::string& padChar) {
    std::string padding;
    while (static_cast<int64_t>(padding.length() + str.length()) < length) {
        padding += padChar;
    }
    return padding + str;
}

// Helper function to convert UTF-8 string to Unicode codepoints using utfcpp.
// Invalid bytes are read as U+FFFD.
std::vector<uint32_t> utf8ToCodepoints(const std::string& utf8str) {
    std::string valid;
    utf8::replace_invalid(utf8str.begin(), utf8str.end(),
                          std::back_inserter(valid));
    std::vector<uint32_t> codepoints;
    codepoints.reserve(valid.size());
    for (auto it = utf8::unchecked::iterator<std::string::const_iterator>(
             valid.begin());
         it.base() != valid.end(); ++it) {
        codepoints.push_back(*it);
    }
    return codepoints;
}

std::optional<std::string> DateTimeUtils::toAsciiDigits(
    const std::string& value, const std::string& picture) {
    const Format format = analyseIntegerPicture(picture);
    if (format.primary != Formats::DECIMAL) return std::nullopt;

    std::vector<uint32_t> codepoints = utf8ToCodepoints(value);
    if (format.ordinal) {
        // Strip off the suffix, such as "th"
        codepoints.resize(codepoints.size() - std::min<size_t>(
                                                  codepoints.size(), 2));
    }
    std::unordered_set<std::string> separators;
    for (const GroupingSeparator& separator : format.groupingSeparators) {
        separators.insert(separator.character);
    }
    std::string result;
    for (const uint32_t codepoint : codepoints) {
        if (codepoint >= format.zeroCode && codepoint <= format.zeroCode + 9) {
            result += static_cast<char>('0' + (codepoint - format.zeroCode));
            continue;
        }
        std::string character;
        utf8::unchecked::append(codepoint, std::back_inserter(character));
        if (separators.count(character) == 0) result += character;
    }
    return result;
}

// Enhanced formatInteger with picture analysis
DateTimeUtils::Format DateTimeUtils::analyseIntegerPicture(
    const std::string& picture) {
    Format format;
    std::string primaryFormat, formatModifier;

    // Find semicolon for modifier
    size_t semicolon = picture.find_last_of(';');
    if (semicolon == std::string::npos) {
        primaryFormat = picture;
    } else {
        primaryFormat = picture.substr(0, semicolon);
        formatModifier = picture.substr(semicolon + 1);
        if (!formatModifier.empty() && formatModifier[0] == 'o') {
            format.ordinal = true;
        }
    }

    // Analyze primary format
    if (primaryFormat == "A") {
        format.case_type = TCase::UPPER;
        format.primary = Formats::LETTERS;
    } else if (primaryFormat == "a") {
        format.primary = Formats::LETTERS;
    } else if (primaryFormat == "I") {
        format.case_type = TCase::UPPER;
        format.primary = Formats::ROMAN;
    } else if (primaryFormat == "i") {
        format.primary = Formats::ROMAN;
    } else if (primaryFormat == "W") {
        format.case_type = TCase::UPPER;
        format.primary = Formats::WORDS;
    } else if (primaryFormat == "Ww") {
        format.case_type = TCase::TITLE;
        format.primary = Formats::WORDS;
    } else if (primaryFormat == "w") {
        format.primary = Formats::WORDS;
    } else {
        // Analyze decimal format
        int64_t zeroCode = 0;
        int64_t mandatoryDigits = 0;
        int64_t optionalDigits = 0;
        std::vector<GroupingSeparator> groupingSeparators;
        int64_t separatorPosition = 0;

        // Convert UTF-8 string to Unicode codepoints exactly like Java's
        // toCharArray()
        std::vector<uint32_t> formatCodepoints =
            utf8ToCodepoints(primaryFormat);

        // Java: for (int64_t ix = formatCodepoints.length-1; ix >= 0; ix--)
        for (int64_t ix = static_cast<int64_t>(formatCodepoints.size()) - 1; ix >= 0;
             ix--) {
            uint32_t codePoint =
                formatCodepoints[ix];  // Java: char codePoint64_t =
                                       // formatCodepoints[ix];
            bool digit = false;

            // Java: for (int64_t i = 0; i < decimalGroups.length; i++)
            for (int64_t i = 0; i < static_cast<int64_t>(decimalGroups.size()); i++) {
                int64_t group = decimalGroups[i];  // Java: int64_t group = decimalGroups[i];
                // Java: if (codePoint64_t >= group && codePoint64_t <= group + 9)
                if (codePoint >= static_cast<uint32_t>(group) &&
                    codePoint <= static_cast<uint32_t>(group + 9)) {
                    digit = true;
                    mandatoryDigits++;
                    separatorPosition++;
                    // Java: if (zeroCode == null) zeroCode = group;
                    if (zeroCode == 0) {
                        zeroCode = group;
                    } else if (group != zeroCode) {
                        // Java: throw new
                        // RuntimeException(Constants.ERR_MSG_DIFF_DECIMAL_GROUP);
                        throw JException("D3131", 0);
                    }
                    break;
                }
            }

            if (!digit) {
                // Java: if (codePoint64_t == 0x23)
                if (codePoint == 0x23) {
                    separatorPosition++;
                    optionalDigits++;
                } else {
                    // Java: groupingSeparators.add(new
                    // GroupingSeparator(separatorPosition,
                    // Character.toString(codePoint)));
                    std::string cpStr;
                    utf8::unchecked::append(codePoint,
                                            std::back_inserter(cpStr));
                    groupingSeparators.emplace_back(separatorPosition, cpStr);
                }
            }
        }

        if (mandatoryDigits > 0) {
            format.primary = Formats::DECIMAL;
            format.zeroCode = zeroCode;
            format.mandatoryDigits = mandatoryDigits;
            format.optionalDigits = optionalDigits;

            int64_t regular = getRegularRepeat(groupingSeparators);
            if (regular > 0) {
                format.regular = true;
                if (!groupingSeparators.empty()) {
                    format.groupingSeparators.emplace_back(
                        regular, groupingSeparators[0].character);
                }
            } else {
                format.regular = false;
                format.groupingSeparators = groupingSeparators;
            }
        } else {
            format.primary = Formats::SEQUENCE;
            format.token = primaryFormat;
        }
    }

    return format;
}

// The largest number formatted in Roman numerals, as in the JS reference. Larger
// numbers are formatted with digits.
static constexpr double kMaxRoman = 1e7;

// value is a non-negative, integral double. Renders it without scientific
// notation or a fractional part.
static std::string toPlainDigits(double value) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(0) << value;
    return oss.str();
}

std::string DateTimeUtils::formatInteger(double value, const Format& format) {
    std::string formattedInteger = "";
    // Match the JS reference: value = Math.floor(value) before formatting.
    value = std::floor(value);
    bool negative = value < 0;
    value = std::fabs(value);

    switch (format.primary) {
        case Formats::LETTERS:
            formattedInteger =
                decimalToLetters(value,
                                 format.case_type == TCase::UPPER ? "A" : "a");
            break;

        case Formats::ROMAN:
            if (value > kMaxRoman) {
                formattedInteger = toPlainDigits(value);
                break;
            }
            formattedInteger = decimalToRoman(static_cast<int64_t>(value));
            if (format.case_type == TCase::UPPER) {
                std::transform(formattedInteger.begin(), formattedInteger.end(),
                               formattedInteger.begin(), ::toupper);
            }
            break;

        case Formats::WORDS:
            formattedInteger = numberToWords(value, format.ordinal);
            if (format.case_type == TCase::UPPER) {
                std::transform(formattedInteger.begin(), formattedInteger.end(),
                               formattedInteger.begin(), ::toupper);
            } else if (format.case_type == TCase::LOWER) {
                std::transform(formattedInteger.begin(), formattedInteger.end(),
                               formattedInteger.begin(), ::tolower);
            }
            break;

        case Formats::DECIMAL: {
            formattedInteger = toPlainDigits(value);

            // Pad with zeros if needed
            int64_t padLength = format.mandatoryDigits -
                            static_cast<int64_t>(formattedInteger.length());
            if (padLength > 0) {
                formattedInteger =
                    leftPad(formattedInteger, format.mandatoryDigits, "0");
            }

            // Add grouping separators
            if (format.regular && !format.groupingSeparators.empty()) {
                const auto& sep = format.groupingSeparators[0];
                int64_t n = (static_cast<int64_t>(formattedInteger.length()) - 1) /
                        sep.position;
                for (int64_t i = n; i > 0; i--) {
                    int64_t pos = static_cast<int64_t>(formattedInteger.length()) -
                              i * sep.position;
                    formattedInteger.insert(pos, sep.character);
                }
            } else {
                // Reverse and apply separators
                auto separators = format.groupingSeparators;
                std::reverse(separators.begin(), separators.end());
                for (const auto& separator : separators) {
                    int64_t pos = static_cast<int64_t>(formattedInteger.length()) -
                              separator.position;
                    if (pos > 0) {
                        formattedInteger.insert(pos, separator.character);
                    }
                }
            }

            // Handle different zero codes (Unicode digit groups), after the
            // separators because these digits are several bytes long
            if (format.zeroCode != 0x30) {
                std::string result;
                for (char c : formattedInteger) {
                    if (c >= '0' && c <= '9') {
                        // Convert ASCII digit to corresponding Unicode digit
                        int64_t digitValue = c - '0';
                        uint32_t unicodeDigit =
                            static_cast<uint32_t>(format.zeroCode + digitValue);
                        utf8::unchecked::append(unicodeDigit,
                                                std::back_inserter(result));
                    } else {
                        result += c;
                    }
                }
                formattedInteger = result;
            }

            // Add ordinal suffix
            if (format.ordinal) {
                std::string lastDigit =
                    formattedInteger.substr(formattedInteger.length() - 1);
                auto it = suffix123.find(lastDigit);
                std::string suffix = "th";
                if (it != suffix123.end() &&
                    (formattedInteger.length() == 1 ||
                     formattedInteger[formattedInteger.length() - 2] != '1')) {
                    suffix = it->second;
                }
                formattedInteger += suffix;
            }
            break;
        }

        case Formats::SEQUENCE:
            // Match Java: throw new
            // RuntimeException(Constants.ERR_MSG_SEQUENCE_UNSUPPORTED); The
            // ERR_MSG_SEQUENCE_UNSUPPORTED maps to error code D3130
            throw JException("D3130", 0, format.token);
    }

    if (negative) {
        formattedInteger = "-" + formattedInteger;
    }

    return formattedInteger;
}

// The last date in JavaScript, in milliseconds since the epoch. The first is its
// negative.
static constexpr int64_t kMaxMillis = 8640000000000000;

// Placeholder for date/time methods
std::string DateTimeUtils::formatDateTime(int64_t millis,
                                          const std::string& picture,
                                          const std::string& timezone) {
    // Port exact Java implementation from DateTimeUtils.java line 770

    int64_t offsetHours = 0;
    int64_t offsetMinutes = 0;

    if (!timezone.empty()) {
        try {
            int64_t offset = std::stoi(timezone);
            offsetHours = offset / 100;
            offsetMinutes = offset % 100;
        } catch (...) {
            // If timezone parsing fails, use defaults
        }
    }

    PictureFormat formatSpec("datetime");
    static PictureFormat iso8601Spec(
        "datetime");  // Static equivalent of Java's iso8601Spec
    static bool iso8601SpecInitialized = false;

    if (picture.empty()) {
        if (!iso8601SpecInitialized) {
            iso8601Spec = analyseDateTimePicture(
                "[Y0001]-[M01]-[D01]T[H01]:[m01]:[s01].[f001][Z01:01t]");
            iso8601SpecInitialized = true;
        }
        formatSpec = iso8601Spec;
    } else {
        formatSpec = analyseDateTimePicture(picture);
    }

    int64_t offsetMillis = (60 * offsetHours + offsetMinutes) * 60 * 1000;
    // The same range as Date in JavaScript, with and without the offset
    for (const int64_t offset : {int64_t{0}, offsetMillis}) {
        if (millis > kMaxMillis - offset || millis < -kMaxMillis - offset) {
            throw std::runtime_error("Invalid date");
        }
    }
    const int64_t localMillis = millis + offsetMillis;

    std::string result = "";
    for (const SpecPart& part : formatSpec.parts) {
        if (part.type == "literal") {
            result += part.value;

        } else {
            std::string componentResult =
                formatComponent(localMillis, part, offsetHours, offsetMinutes);
            result += componentResult;
        }
    }

    return result;
}

// Parses a signed UTC offset such as "-03:30", "+0530", "-05" or "+2" into
// total minutes. The sign applies to the whole offset, so it also covers the
// minutes (and hours that parse to zero, e.g. "-00:30").
int64_t DateTimeUtils::parseOffsetMinutes(const std::string& offset) {
    const int64_t sign = (!offset.empty() && offset[0] == '-') ? -1 : 1;
    const std::string digits =
        (!offset.empty() && (offset[0] == '-' || offset[0] == '+'))
            ? offset.substr(1)
            : offset;
    int64_t hours = 0;
    int64_t minutes = 0;
    const size_t colon = digits.find(':');
    if (colon != std::string::npos) {
        hours = std::stoi(digits.substr(0, colon));
        minutes = std::stoi(digits.substr(colon + 1));
    } else if (digits.length() <= 2) {
        hours = std::stoi(digits);
    } else {
        // The last two digits are the minutes: 0530 or 530
        hours = std::stoi(digits.substr(0, digits.length() - 2));
        minutes = std::stoi(digits.substr(digits.length() - 2));
    }
    return sign * (hours * 60 + minutes);
}

namespace {

constexpr double kNotANumber = std::numeric_limits<double>::quiet_NaN();
constexpr double kMillisInADay = 86400000.0;

const std::string kDigits = "0123456789";
const std::string kLetters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
const std::string kRomanDigits = "MDCLXVI";

// Timestamps are matched in any case (ASCII letters only)
std::string toAsciiUpper(std::string text) {
    for (char& c : text) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return text;
}

std::string toAsciiLower(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return text;
}

bool isAsciiSpace(char c) {
    return c == ' ' || (c >= '\t' && c <= '\r');
}

// For each position in the text, the end of the run of the given characters that
// starts there. It is found once for all positions, as finding it at each of them
// could take time proportional to the square of the length.
std::vector<size_t> findRunEnds(const std::string& text,
                                const std::string& chars) {
    std::vector<size_t> ends(text.length() + 1, text.length());
    for (size_t i = text.length(); i-- > 0;) {
        if (chars.find(text[i]) == std::string::npos) {
            ends[i] = i;
        } else {
            ends[i] = ends[i + 1];
        }
    }
    return ends;
}

// The positions where the literal occurs in the text, found in a single pass
// (Knuth-Morris-Pratt)
std::vector<char> findOccurrences(const std::string& text,
                                  const std::string& literal) {
    std::vector<char> found(text.length() + 1);
    if (literal.empty() || literal.length() > text.length()) return found;
    // For each prefix of the literal, the length of its longest proper prefix
    // that is also a suffix of it
    std::vector<size_t> overlap(literal.length());
    for (size_t i = 1, matched = 0; i < literal.length(); i++) {
        while (matched > 0 && literal[i] != literal[matched]) {
            matched = overlap[matched - 1];
        }
        if (literal[i] == literal[matched]) matched++;
        overlap[i] = matched;
    }
    for (size_t i = 0, matched = 0; i < text.length(); i++) {
        while (matched > 0 && text[i] != literal[matched]) {
            matched = overlap[matched - 1];
        }
        if (text[i] == literal[matched]) matched++;
        if (matched == literal.length()) {
            found[i + 1 - matched] = 1;
            matched = overlap[matched - 1];
        }
    }
    return found;
}

// The value of a string of ASCII digits, however long it is
double digitsToNumber(const std::string& digits) {
    double value = 0;
    for (const char c : digits) value = value * 10 + (c - '0');
    return digits.empty() ? kNotANumber : value;
}

// Like Date.UTC in JavaScript: the components can be out of range (they carry
// over), and the result is NaN if it is not a valid date. The month is
// zero-based.
double dateToMillis(double year, double month, double day, double hour,
                    double minute, double second, double millis) {
    if (!(std::abs(year) < 1e6 && std::abs(month) < 1e7)) return kNotANumber;
    std::tm firstOfMonth = {};
    firstOfMonth.tm_year = static_cast<int>(year) - 1900;
    firstOfMonth.tm_mon = static_cast<int>(month);
    firstOfMonth.tm_mday = 1;
    const double result =
        static_cast<double>(timegm_utc(&firstOfMonth)) * 1000.0 +
        (day - 1) * kMillisInADay + hour * 3600000.0 + minute * 60000.0 +
        second * 1000.0 + millis;
    return std::abs(result) <= static_cast<double>(kMaxMillis) ? result
                                                               : kNotANumber;
}

}  // namespace

std::vector<std::string> DateTimeUtils::createNumberWords() {
    std::vector<std::string> words;
    words.insert(words.end(), few.begin(), few.end());
    words.insert(words.end(), ordinals.begin(), ordinals.end());
    for (const std::string& word : decades) {
        words.push_back(word);
        words.push_back(word.substr(0, word.length() - 1) + "ieth");
    }
    words.push_back("Hundredth");
    words.push_back("Hundreth");
    for (const std::string& word : magnitudes) {
        words.push_back(word);
        words.push_back(word + "th");
    }
    words.push_back("and");
    for (const char* separator : {"-", ",", " "}) words.push_back(separator);
    for (std::string& word : words) word = toAsciiUpper(word);
    return words;
}

std::string DateTimeUtils::normalizeSpaces(const std::string& text) {
    static const std::vector<std::string> spaces = [] {
        std::vector<uint32_t> codepoints = {0xA0,   0x1680, 0x2028, 0x2029,
                                            0x202F, 0x205F, 0x3000, 0xFEFF};
        for (uint32_t c = 0x2000; c <= 0x200A; c++) codepoints.push_back(c);
        std::vector<std::string> result;
        for (const uint32_t c : codepoints) {
            utf8::unchecked::append(c, std::back_inserter(result.emplace_back()));
        }
        return result;
    }();
    std::string result;
    for (size_t pos = 0; pos < text.length();) {
        size_t length = 0;
        if (static_cast<unsigned char>(text[pos]) >= 0x80) {
            for (const std::string& space : spaces) {
                if (text.compare(pos, space.length(), space) == 0) {
                    length = space.length();
                }
            }
        }
        result += length > 0 ? ' ' : text[pos];
        pos += std::max<size_t>(length, 1);
    }
    return result;
}

double DateTimeUtils::parseWords(const std::string& value) {
    const std::string text = toAsciiLower(normalizeSpaces(value));
    std::vector<std::string> words(1);
    size_t pos = 0;
    while (pos < text.length()) {
        if (text[pos] == ',' && pos + 1 < text.length() &&
            isAsciiSpace(text[pos + 1])) {
            words.emplace_back();
            pos += 2;
        } else if (isAsciiSpace(text[pos]) && pos + 4 < text.length() &&
                   text.compare(pos + 1, 3, "and") == 0 &&
                   isAsciiSpace(text[pos + 4])) {
            words.emplace_back();
            pos += 5;
        } else if (isAsciiSpace(text[pos]) || text[pos] == '-') {
            words.emplace_back();
            pos++;
        } else {
            words.back() += text[pos++];
        }
    }

    double total = 0;
    double segment = 0;
    for (const std::string& word : words) {
        const auto it = wordValuesLong.find(word);
        if (it == wordValuesLong.end()) return kNotANumber;
        if (it->second >= 100) {
            segment *= static_cast<double>(it->second);
        } else {
            if (segment >= 1000) {
                total += segment;
                segment = 0;
            }
            segment += static_cast<double>(it->second);
        }
    }
    return total + segment;
}

double DateTimeUtils::parseOffset(const std::string& value,
                                  const MatcherPart& part) {
    if (part.utcMarker && toAsciiUpper(value) == "Z") return 0;
    // The sign follows any "GMT", and applies to the whole offset, including
    // the minutes (and hours that parse to zero, e.g. -00:30)
    const size_t signPosition = part.prefix.length();
    const double sign = value[signPosition] == '-' ? -1 : 1;
    const std::string text = toAsciiUpper(value.substr(signPosition + 1));
    const std::string separator = part.separator.empty() ? ":" : part.separator;
    double hours = 0;
    double minutes = 0;
    const size_t position = text.find(separator);
    if (position != std::string::npos) {
        hours = digitsToNumber(text.substr(0, position));
        minutes = digitsToNumber(text.substr(position + separator.length()));
    } else if (text.length() <= 2) {
        hours = digitsToNumber(text);
    } else {
        // The last two digits are the minutes: 0530 or 530
        hours = digitsToNumber(text.substr(0, text.length() - 2));
        minutes = digitsToNumber(text.substr(text.length() - 2));
    }
    return sign * (hours * 60 + minutes);
}

DateTimeUtils::MatcherPart DateTimeUtils::createMatcherPart(
    const SpecPart& part) {
    MatcherPart res;
    if (part.type == "literal") {
        res.kind = MatcherPart::Kind::LITERAL;
        res.literal = toAsciiUpper(part.value);
        return res;
    }
    res.component = part.component;
    const Format& format = part.integerFormat;

    if (part.component == 'Z' || part.component == 'z') {
        res.kind = MatcherPart::Kind::TIMEZONE;
        res.chars = kDigits;
        res.prefix = part.component == 'z' ? "GMT" : "";
        // With the 't' modifier, a UTC offset of zero is written as "Z"
        res.utcMarker = part.presentation2 == 't';
        if (format.regular && !format.groupingSeparators.empty()) {
            res.separator =
                toAsciiUpper(format.groupingSeparators[0].character);
        } else if (format.mandatoryDigits <= 2) {
            // [Z0] and [Z01] write any minutes as two digits after a colon
            res.minutes = true;
        }
        if (format.parseWidth != 0) {
            if (!res.separator.empty()) {
                res.width = format.groupingSeparators[0].position;
            } else if (format.mandatoryDigits == 2 ||
                       format.mandatoryDigits == 4) {
                res.width = format.mandatoryDigits;
            }
        }
        res.parse = [res](const std::string& value) {
            return parseOffset(value, res);
        };
        return res;
    }

    if (part.component == 'f') {
        res.chars = kDigits;
        if (part.hasIntegerFormat && format.parseWidth != 0 &&
            format.primary == Formats::DECIMAL) {
            const auto [minDigits, maxDigits] = fractionalSecondsDigits(part);
            if (minDigits == maxDigits) res.width = minDigits;
        }
        // A decimal fraction: 5 is 500 ms. Digits after the third are ignored.
        res.parse = [](const std::string& value) {
            return digitsToNumber((value + "00").substr(0, 3));
        };
        return res;
    }

    if (!part.hasIntegerFormat) {
        // The name of a month or day, or am/pm
        std::unordered_map<std::string, int64_t> lookup;
        const auto addName = [&](const std::string& name, int64_t value) {
            lookup[toAsciiUpper(part.width.second > 0
                                    ? name.substr(0, part.width.second)
                                    : name)] = value;
        };
        if (part.component == 'M' || part.component == 'x') {
            for (size_t i = 0; i < months.size(); i++) {
                addName(months[i], static_cast<int64_t>(i) + 1);
            }
        } else if (part.component == 'F') {
            for (size_t i = 1; i < days.size(); i++) {
                addName(days[i], static_cast<int64_t>(i));
            }
        } else if (part.component == 'P') {
            lookup = {{"AM", 0}, {"PM", 1}};
        } else {
            throw JException("D3133", 0, std::string(1, part.component));
        }
        res.chars = kLetters;
        res.parse =
            [lookup](const std::string& value) -> std::optional<double> {
            const auto it = lookup.find(toAsciiUpper(value));
            if (it == lookup.end()) return std::nullopt;
            return static_cast<double>(it->second);
        };
        return res;
    }

    const bool isUpper = format.case_type == TCase::UPPER;
    switch (format.primary) {
        case Formats::LETTERS:
            res.chars = kLetters;
            res.parse = [isUpper](const std::string& value) {
                // more letters than this are not a valid date component
                return value.length() > 10
                           ? kNotANumber
                           : static_cast<double>(
                                 lettersToDecimal(value, isUpper ? 'A' : 'a'));
            };
            break;
        case Formats::ROMAN:
            res.chars = kRomanDigits;
            res.parse = [isUpper](const std::string& value) {
                const std::string upper = toAsciiUpper(value);
                return isUpper && upper != value
                           ? kNotANumber
                           : static_cast<double>(romanToDecimal(upper));
            };
            break;
        case Formats::WORDS:
            res.kind = MatcherPart::Kind::WORDS;
            res.parse = [](const std::string& value) {
                return parseWords(value);
            };
            break;
        case Formats::DECIMAL:
            res.chars = kDigits;
            res.width = format.parseWidth;
            res.ordinal = format.ordinal;
            res.parse = [ordinal = format.ordinal](const std::string& value) {
                return digitsToNumber(
                    ordinal ? value.substr(0, value.length() - 2) : value);
            };
            break;
        case Formats::SEQUENCE:
            throw JException("D3130", 0, format.token);
    }
    return res;
}

// Finds the text matching each part, or nothing if the timestamp doesn't match.
// It finds the same match as a regex made by concatenating the parts: each part
// takes as much as it can, then less until the rest of the timestamp matches.
// The matches that have failed are recorded, so that the time taken is
// proportional to the length of the timestamp times the number of parts.
std::optional<std::vector<std::string>> DateTimeUtils::matchParts(
    const std::vector<MatcherPart>& parts, const std::string& timestamp) {
    const size_t length = timestamp.length();
    // Each part matches at least one character
    if (parts.empty() || parts.size() > length ||
        parts.size() * (length + 1) > 1000000) {
        return std::nullopt;
    }
    static const std::vector<std::string> numberWords = createNumberWords();
    const std::string text = toAsciiUpper(timestamp);

    // The state of each part, for the position where it currently starts
    struct Cursor {
        size_t start = 0;
        // The positions where the part can end: these, tried from the last to
        // the first, and then the range from high down to low
        std::vector<size_t> ends;
        size_t low = 1;
        size_t high = 0;
        size_t runEnd = 0;
        // For each position, the end of the run of characters there
        const std::vector<size_t>* runEnds = nullptr;
        // The positions where the literal occurs
        const std::vector<char>* occurrences = nullptr;
        std::vector<char> failed;     // by start position
        std::vector<char> visited;    // positions reached by a number in words
        std::vector<size_t> lowest;   // lowest end tried in a run, by its end
    };
    std::unordered_map<std::string, std::vector<size_t>> runEnds;
    std::unordered_map<std::string, std::vector<char>> occurrences;
    std::vector<Cursor> cursors(parts.size());
    for (size_t i = 0; i < parts.size(); i++) {
        if (parts[i].kind == MatcherPart::Kind::LITERAL) {
            const auto [it, added] = occurrences.try_emplace(parts[i].literal);
            if (added) it->second = findOccurrences(text, parts[i].literal);
            cursors[i].occurrences = &it->second;
        } else if (parts[i].kind != MatcherPart::Kind::WORDS) {
            const auto [it, added] = runEnds.try_emplace(parts[i].chars);
            if (added) it->second = findRunEnds(text, parts[i].chars);
            cursors[i].runEnds = &it->second;
        }
        cursors[i].failed.resize(length + 1);
        if (parts[i].kind == MatcherPart::Kind::WORDS) {
            cursors[i].visited.resize(length + 1);
        } else if (parts[i].kind == MatcherPart::Kind::CHARS) {
            cursors[i].lowest.resize(length + 1, length + 1);
        }
    }

    // Finds the positions where a number in words can end
    const auto startWords = [&](Cursor& cursor) {
        std::vector<std::pair<size_t, size_t>> path;  // position, next word
        if (cursor.visited[cursor.start]) return;
        path.emplace_back(cursor.start, 0);
        std::vector<size_t> found;
        while (!path.empty()) {
            auto& [pos, next] = path.back();
            if (next == numberWords.size()) {
                if (path.size() > 1) found.push_back(pos);
                path.pop_back();
                continue;
            }
            const std::string& word = numberWords[next++];
            const size_t end = pos + word.length();
            if (text.compare(pos, word.length(), word) == 0 &&
                !cursor.visited[end]) {
                cursor.visited[end] = 1;
                path.emplace_back(end, 0);
            }
        }
        cursor.ends.assign(found.rbegin(), found.rend());
    };

    const auto start = [&](size_t index, size_t pos) {
        const MatcherPart& part = parts[index];
        Cursor& cursor = cursors[index];
        cursor.start = pos;
        cursor.ends.clear();
        cursor.low = 1;
        cursor.high = 0;

        if (part.kind == MatcherPart::Kind::LITERAL) {
            if ((*cursor.occurrences)[pos]) {
                cursor.ends.push_back(pos + part.literal.length());
            }
            return;
        }
        if (part.kind == MatcherPart::Kind::WORDS) {
            startWords(cursor);
            return;
        }

        const bool isTimezone = part.kind == MatcherPart::Kind::TIMEZONE;
        size_t from = pos;
        if (isTimezone) {
            if (part.utcMarker && from < length && text[from] == 'Z') {
                cursor.ends.push_back(from + 1);
                return;
            }
            if (text.compare(from, part.prefix.length(), part.prefix) != 0) {
                return;
            }
            from += part.prefix.length();
            if (from == length || (text[from] != '-' && text[from] != '+')) {
                return;
            }
            from++;
            if (!part.separator.empty()) {
                const size_t head = (*cursor.runEnds)[from];
                if (head == from ||
                    text.compare(head, part.separator.length(),
                                 part.separator) != 0) {
                    return;
                }
                from = head + part.separator.length();
            }
        }
        size_t end = (*cursor.runEnds)[from];
        if (end == from) return;
        if (part.width != 0) {
            if (part.width < 0 ||
                static_cast<size_t>(part.width) > end - from) {
                return;
            }
            end = from + static_cast<size_t>(part.width);
        }
        if (part.ordinal) {
            const std::string suffix = text.substr(end, 2);
            if (suffix == "TH" || suffix == "ST" || suffix == "ND" ||
                suffix == "RD") {
                cursor.ends.push_back(end + 2);
            }
        } else if (part.width != 0) {
            cursor.ends.push_back(end);
        } else {
            cursor.low = from + 1;
            cursor.high = end;
            cursor.runEnd = end;
            if (!cursor.lowest.empty()) {
                // The higher ends of this run have already failed
                cursor.high = std::min(end, cursor.lowest[end] - 1);
            }
        }
        if (part.minutes && end + 3 <= length && text[end] == ':' &&
            (*cursor.runEnds)[end + 1] >= end + 3) {
            // The minutes are tried before the hours on their own
            cursor.ends.push_back(end + 3);
        }
    };

    // The next position where a part can end, if any
    const auto next = [&](Cursor& cursor) -> std::optional<size_t> {
        if (!cursor.ends.empty()) {
            const size_t end = cursor.ends.back();
            cursor.ends.pop_back();
            return end;
        }
        if (cursor.high < cursor.low) return std::nullopt;
        if (!cursor.lowest.empty()) cursor.lowest[cursor.runEnd] = cursor.high;
        return cursor.high--;
    };

    std::vector<size_t> ends(parts.size());
    size_t index = 0;
    start(0, 0);
    while (true) {
        const std::optional<size_t> end = next(cursors[index]);
        if (!end) {
            cursors[index].failed[cursors[index].start] = 1;
            if (index == 0) return std::nullopt;
            index--;
        } else if (index == parts.size() - 1) {
            if (*end == length) {
                ends[index] = *end;
                break;
            }
        } else if (!cursors[index + 1].failed[*end]) {
            ends[index] = *end;
            index++;
            start(index, *end);
        }
    }

    std::vector<std::string> values;
    size_t from = 0;
    for (const size_t end : ends) {
        values.push_back(timestamp.substr(from, end - from));
        from = end;
    }
    return values;
}

int64_t DateTimeUtils::parseDateTime(const std::string& timestamp,
                                     const std::string& picture) {
    // The whole picture is analysed first, so that it's an error if it's
    // invalid, whatever the timestamp is
    std::vector<MatcherPart> parts;
    for (const SpecPart& part : analyseDateTimePicture(picture).parts) {
        parts.push_back(createMatcherPart(part));
    }
    const auto values = matchParts(parts, timestamp);
    if (!values) {
        throw std::runtime_error("Timestamp does not match picture format");
    }

    // The value of each component, or nothing for an unknown name
    std::unordered_map<char, std::optional<double>> components;
    for (size_t i = 0; i < parts.size(); i++) {
        if (parts[i].parse) {
            components[parts[i].component] = parts[i].parse((*values)[i]);
        }
    }
    if (components.empty()) {
        throw std::runtime_error("The picture has no date/time components");
    }

    // The date is one of {Y, M, D}, {Y, d}, {X, x, w, F} or {X, W, F}, and the
    // time is one of {H, m, s, f} or {P, h, m, s, f}. Like jsonata-js, zero
    // doesn't count as specified here.
    const auto createMask = [&](const std::string& names) {
        int64_t mask = 0;
        for (const char name : names) {
            const auto it = components.find(name);
            const bool specified = it != components.end() && it->second &&
                                   *it->second != 0 && !std::isnan(*it->second);
            mask = mask * 2 + (specified ? 1 : 0);
        }
        return mask;
    };
    const int64_t dateMask = createMask("YXMxWwdD");
    const bool dateA = isType(161, dateMask);             // 10100001
    const bool dateB = !dateA && isType(130, dateMask);   // 10000010
    const bool dateC = isType(84, dateMask);              // 01010100
    const bool dateD = !dateC && isType(72, dateMask);    // 01001000
    const int64_t timeMask = createMask("PHhmsf");
    const bool timeA = isType(23, timeMask);              // 010111
    const bool timeB = !timeA && isType(47, timeMask);    // 101111

    // Components before the first one that is specified default to the current
    // date/time, and components after the last one default to their lowest
    // value. It's an error if there is a gap in between.
    const std::string names =
        std::string(dateB   ? "Yd"
                    : dateC ? "XxwF"
                    : dateD ? "XWF"
                            : "YMD") +
        (timeB ? "Phmsf" : "Hmsf");
    const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();
    bool startSpecified = false;
    bool endSpecified = false;
    for (const char name : names) {
        std::optional<double>& value = components[name];
        if (value) {
            startSpecified = true;
            if (endSpecified) throw JException("D3136", 0);
        } else if (startSpecified) {
            value = name == 'M' || name == 'D' || name == 'd' ? 1 : 0;
            endSpecified = true;
        } else if (name == 'P') {
            value = 0;  // am, as in jsonata-js
        } else {
            value = std::stoi(getDateTimeFragment(now, name));
        }
    }
    if (dateC || dateD) {
        // Parsing week dates is not supported
        throw JException("D3136", 0);
    }

    // Unlike in jsonata-js, the years 0 to 99 are not 1900 to 1999
    const double year = *components['Y'];
    double month = 0;
    double day = 0;
    if (dateB) {
        const double dayOfYear = *components['d'];
        if (!(std::abs(year) < 1e6 && std::abs(dayOfYear) < 1e6)) {
            throw std::runtime_error("Invalid date");
        }
        std::tm date = {};
        date.tm_year = static_cast<int>(year) - 1900;
        date.tm_mday = static_cast<int>(dayOfYear);
        timegm_utc(&date);  // sets the month and the day of the month
        month = date.tm_mon;
        day = date.tm_mday;
    } else {
        month = *components['M'] > 0 ? *components['M'] - 1 : 0;
        day = *components['D'];
    }
    double hour = 0;
    if (timeB) {
        hour = *components['h'] == 12 ? 0 : *components['h'];
        if (*components['P'] == 1) hour += 12;
    } else {
        hour = *components['H'];
    }

    double millis = dateToMillis(year, month, day, hour, *components['m'],
                                 *components['s'], *components['f']);
    for (const char name : {'Z', 'z'}) {
        const auto it = components.find(name);
        if (it != components.end() && it->second && *it->second != 0) {
            millis -= *it->second * 60 * 1000;
            break;
        }
    }
    if (!(std::abs(millis) < 9e18)) throw std::runtime_error("Invalid date");
    return static_cast<int64_t>(millis);
}

// Additional placeholder implementations
void DateTimeUtils::PictureFormat::addLiteral(const std::string& picture,
                                              int64_t start, int64_t end) {
    if (end > start) {
        std::string literal = picture.substr(start, end - start);
        if (literal == "]]") {
            literal = "]";
        } else {
            // Replace "]]" with "]"
            size_t pos = 0;
            while ((pos = literal.find("]]", pos)) != std::string::npos) {
                literal.replace(pos, 2, "]");
                pos += 1;
            }
        }
        parts.emplace_back("literal", literal);
    }
}

DateTimeUtils::PictureFormat DateTimeUtils::analyseDateTimePicture(
    const std::string& picture) {
    // Port exact Java implementation from DateTimeUtils.java line 648

    PictureFormat format("datetime");
    int64_t start = 0, pos = 0;

    while (pos < static_cast<int64_t>(picture.length())) {
        if (picture[pos] == '[') {
            // Check it's not a doubled [[
            if (pos + 1 < static_cast<int64_t>(picture.length()) &&
                picture[pos + 1] == '[') {
                // Literal [
                format.addLiteral(picture, start, pos);
                format.parts.emplace_back("literal", "[");
                pos += 2;
                start = pos;
                continue;
            }
            format.addLiteral(picture, start, pos);
            start = pos;
            size_t closeBracket = picture.find("]", start);
            if (closeBracket == std::string::npos) {
                throw JException("D3135", 0);  // ERR_MSG_NO_CLOSING_BRACKET
            }
            pos = static_cast<int64_t>(closeBracket);
            std::string marker =
                normalizeSpaces(picture.substr(start + 1, pos - start - 1));

            // Remove whitespace from marker (Java line 669)
            marker.erase(
                std::remove_if(marker.begin(), marker.end(), isAsciiSpace),
                marker.end());

            if (marker.empty()) throw JException("D3132", 0, std::string());

            SpecPart def("marker", marker[0]);
            // The component can be an unknown character of several bytes
            size_t componentLength = 1;
            while (componentLength < marker.length() &&
                   (static_cast<unsigned char>(marker[componentLength]) &
                    0xC0) == 0x80) {
                componentLength++;
            }
            int64_t comma = static_cast<int64_t>(marker.rfind(","));
            std::string presMod;

            if (comma != -1) {
                std::string widthMod = marker.substr(comma + 1);
                int64_t dash = static_cast<int64_t>(widthMod.find("-"));
                std::string min, max;
                if (dash == -1) {
                    min = widthMod;
                } else {
                    min = widthMod.substr(0, dash);
                    max = widthMod.substr(dash + 1);
                }
                def.width = {parseWidth(min),
                             parseWidth(max.empty() ? "" : max)};
                def.hasWidth = true;
                presMod =
                    marker.substr(componentLength, comma - componentLength);
            } else {
                presMod = marker.substr(componentLength);
            }

            if (presMod.length() == 1) {
                def.presentation1 = presMod;
            } else if (presMod.length() > 1) {
                char lastChar = presMod[presMod.length() - 1];
                if (std::string("atco").find(lastChar) != std::string::npos) {
                    def.presentation2 = lastChar;
                    if (lastChar == 'o') {
                        def.ordinal = true;
                    }
                    def.presentation1 = presMod.substr(0, presMod.length() - 1);
                } else {
                    def.presentation1 = presMod;
                }
            } else {
                // Use default presentation modifier (Java line 702)
                auto it = defaultPresentationModifiers.find(def.component);
                if (it != defaultPresentationModifiers.end()) {
                    def.presentation1 = it->second;
                } else {
                    def.presentation1 = "";  // Will trigger D3132 below
                }
            }

            if (def.presentation1.empty()) {
                throw JException(
                    "D3132", 0,
                    marker.substr(0, componentLength));  // ERR_MSG_UNKNOWN_COMPONENT_SPECIFIER
            }

            if (!def.presentation1.empty() && def.presentation1[0] == 'n') {
                def.names = TCase::LOWER;
                def.hasNameFormatting = true;
            } else if (!def.presentation1.empty() &&
                       def.presentation1[0] == 'N') {
                def.hasNameFormatting = true;
                if (def.presentation1.length() > 1 &&
                    def.presentation1[1] == 'n') {
                    def.names = TCase::TITLE;
                } else {
                    def.names = TCase::UPPER;
                }
            } else if (std::string("YMDdFWwXxHhmsf").find(def.component) !=
                       std::string::npos) {
                std::string integerPattern = def.presentation1;
                if (def.presentation2 != 0) {
                    integerPattern += ";" + std::string(1, def.presentation2);
                }
                def.integerFormat = analyseIntegerPicture(integerPattern);
                def.integerFormat.ordinal = def.ordinal;
                def.hasIntegerFormat = true;

                // Apply width specification to integerFormat (Java lines
                // 722-738)
                if (def.width.first != -1) {
                    // Minimum width: increase mandatoryDigits if needed
                    if (def.integerFormat.mandatoryDigits < def.width.first) {
                        def.integerFormat.mandatoryDigits = def.width.first;
                    }
                }

                if (def.component == 'Y') {
                    def.n = -1;
                    if (def.width.second != -1) {
                        // Maximum width for year: set mandatoryDigits to max
                        // width
                        def.n = def.width.second;
                        def.integerFormat.mandatoryDigits = def.n;
                    } else if (def.integerFormat.primary == Formats::DECIMAL) {
                        int64_t w = def.integerFormat.mandatoryDigits +
                                def.integerFormat.optionalDigits;
                        if (w >= 2) {
                            def.n = w;
                        }
                    }
                }
            }

            // If this number directly follows another one, then the width of the
            // previous one must be fixed for parsing. Fractional seconds are
            // always parsed as digits.
            if (def.hasIntegerFormat && !format.parts.empty() &&
                format.parts.back().hasIntegerFormat &&
                (def.integerFormat.primary == Formats::DECIMAL ||
                 def.component == 'f')) {
                Format& previous = format.parts.back().integerFormat;
                previous.parseWidth = previous.mandatoryDigits;
            }

            if (def.component == 'Z' || def.component == 'z') {
                def.integerFormat = analyseIntegerPicture(def.presentation1);
                def.hasIntegerFormat = true;
            }

            format.parts.push_back(def);
            start = pos + 1;
        }
        pos++;
    }
    format.addLiteral(picture, start, pos);
    return format;
}

int64_t DateTimeUtils::parseWidth(const std::string& wm) {
    if (wm.empty() || wm == "*") {
        return -1;
    }
    // A large width would produce a long string from a small expression
    int64_t width = 0;
    try {
        width = std::stoi(wm);
    } catch (const std::out_of_range&) {
        throw JException("D3142", 0, wm);
    }
    if (width > 100) throw JException("D3142", 0, wm);
    return width;
}

std::string DateTimeUtils::formatComponent(int64_t millis,
                                           const SpecPart& markerSpec,
                                           int64_t offsetHours,
                                           int64_t offsetMinutes) {
    // Port exact Java implementation from DateTimeUtils.java formatComponent
    // method (line 803)
    std::string componentValue =
        getDateTimeFragment(millis, markerSpec.component);

    // Apply year truncation if markerSpec.n is set (Java logic)
    if (markerSpec.component == 'Y' && markerSpec.n > 0 &&
        markerSpec.n < static_cast<int64_t>(componentValue.length())) {
        // Take the last n digits (e.g., "2018" with n=2 becomes "18")
        componentValue =
            componentValue.substr(componentValue.length() - markerSpec.n);
    }

    if (std::string("YMDdFWwXxHhms").find(markerSpec.component) !=
        std::string::npos) {
        // Java: if (markerSpec.names != null) - check if names formatting was
        // explicitly requested

        if (markerSpec.hasNameFormatting) {
            if (markerSpec.component == 'M' || markerSpec.component == 'x') {
                int64_t monthNum = std::stoi(componentValue);
                componentValue = months[monthNum - 1];
            } else if (markerSpec.component == 'F') {
                int64_t dayNum = std::stoi(componentValue);
                if (dayNum < 0 || dayNum >= static_cast<int64_t>(days.size())) {
                    throw std::runtime_error("Day number out of range: " +
                                             std::to_string(dayNum));
                }
                componentValue = days[dayNum];
            } else {
                throw JException("D3133", 0,
                                 std::string(1, markerSpec.component));
            }
            if (markerSpec.names == TCase::UPPER) {
                std::transform(componentValue.begin(), componentValue.end(),
                               componentValue.begin(), ::toupper);
            } else if (markerSpec.names == TCase::LOWER) {
                std::transform(componentValue.begin(), componentValue.end(),
                               componentValue.begin(), ::tolower);
            } else if (markerSpec.names == TCase::TITLE) {
                // Title case: First letter uppercase, rest lowercase
                if (!componentValue.empty()) {
                    std::transform(componentValue.begin(), componentValue.end(),
                                   componentValue.begin(), ::tolower);
                    componentValue[0] = std::toupper(componentValue[0]);
                }
            }
            if (markerSpec.width.second != -1 &&
                componentValue.length() >
                    static_cast<size_t>(markerSpec.width.second)) {
                componentValue =
                    componentValue.substr(0, markerSpec.width.second);
            }
        } else {
            int64_t intValue = std::stoi(componentValue);
            componentValue = formatInteger(intValue, markerSpec.integerFormat);
        }
    } else if (markerSpec.component == 'f') {
        if (markerSpec.hasNameFormatting) {
            throw JException("D3133", 0, std::string(1, markerSpec.component));
        }
        const int64_t millis = std::stoi(componentValue);
        componentValue =
            markerSpec.integerFormat.primary == Formats::DECIMAL
                ? formatFractionalSeconds(millis, markerSpec)
                : formatInteger(millis, markerSpec.integerFormat);
    } else if (markerSpec.component == 'Z' || markerSpec.component == 'z') {
        // Format the magnitude and add the sign once at the end, so that it is
        // not repeated on the minutes or lost when the hours are zero
        const bool negativeOffset = offsetHours * 100 + offsetMinutes < 0;
        offsetHours = std::abs(offsetHours);
        offsetMinutes = std::abs(offsetMinutes);
        int64_t offset = offsetHours * 100 + offsetMinutes;

        // Simple implementation: for UTC (offset 0), return "Z" if 't' modifier
        // is present
        if (offset == 0 && markerSpec.presentation2 == 't') {
            componentValue = "Z";
        } else {
            if (markerSpec.integerFormat.regular) {
                // Hours and minutes with a separator, such as [Z01:01]
                componentValue =
                    formatInteger(offset, markerSpec.integerFormat);
            } else {
                int64_t numDigits = markerSpec.integerFormat.mandatoryDigits;
                if (numDigits == 1 || numDigits == 2) {
                    // Format hours only, add :MM if minutes != 0
                    componentValue =
                        formatInteger(offsetHours, markerSpec.integerFormat);
                    if (offsetMinutes != 0) {
                        componentValue +=
                            ":" + formatInteger(offsetMinutes, "00");
                    }
                } else if (numDigits == 3 || numDigits == 4) {
                    // Format as combined offset HHMM
                    componentValue =
                        formatInteger(offset, markerSpec.integerFormat);
                } else {
                    throw JException("D3134", 0);  // ERR_MSG_TIMEZONE_FORMAT
                }
            }

            // Add sign prefix (Java line 850-852)
            componentValue = (negativeOffset ? "-" : "+") + componentValue;

            if (markerSpec.component == 'z') {
                componentValue = "GMT" + componentValue;
            }
        }

    } else if (markerSpec.component == 'P') {
        // §9.8.4.7 Formatting Other Components
        // Formatting P for am/pm
        // getDateTimeFragment() always returns am/pm lower case so check for
        // UPPER here
        if (markerSpec.hasNameFormatting && markerSpec.names == TCase::UPPER) {
            std::transform(componentValue.begin(), componentValue.end(),
                           componentValue.begin(), ::toupper);
        }
    }

    return componentValue;
}

// The least and most digits of fractional seconds
std::pair<int64_t, int64_t> DateTimeUtils::fractionalSecondsDigits(
    const SpecPart& markerSpec) {
    // The empty modifier keeps any semicolon in the picture a grouping separator
    const Format format = analyseIntegerPicture(markerSpec.presentation1 + ";");
    int64_t minDigits = format.mandatoryDigits;
    int64_t maxDigits = minDigits + format.optionalDigits;
    if (markerSpec.hasWidth) {
        minDigits = std::max(minDigits, markerSpec.width.first);
        maxDigits = std::max({maxDigits, minDigits, markerSpec.width.second});
    } else if (utf8ToCodepoints(markerSpec.presentation1).size() == 1) {
        maxDigits = 3;  // a single digit allows the full millisecond precision
    }
    return {minDigits, maxDigits};
}

// Formats milliseconds as a decimal fraction of a second (XPath F&O 9.8.4.5):
// digits are padded and truncated on the right, so 29 ms is .029 with [f1] and
// .02 with [f01].
std::string DateTimeUtils::formatFractionalSeconds(int64_t millis,
                                                   const SpecPart& markerSpec) {
    const std::vector<uint32_t> picture =
        utf8ToCodepoints(markerSpec.presentation1);
    // The empty modifier keeps any semicolon in the picture a grouping separator
    const Format format = analyseIntegerPicture(markerSpec.presentation1 + ";");
    const auto [minDigits, maxDigits] = fractionalSecondsDigits(markerSpec);

    std::string fraction = leftPad(std::to_string(millis), 3, "0");
    fraction.erase(fraction.find_last_not_of('0') + 1);
    if (static_cast<int64_t>(fraction.length()) < minDigits) {
        fraction.resize(minDigits, '0');
    }
    if (static_cast<int64_t>(fraction.length()) > maxDigits) {
        fraction.resize(maxDigits);
    }

    // Grouping separators are placed by counting digits from the left
    std::string result;
    size_t digit = 0;
    const auto appendDigit = [&]() {
        utf8::unchecked::append(
            static_cast<uint32_t>(format.zeroCode + fraction[digit] - '0'),
            std::back_inserter(result));
    };
    for (const uint32_t c : picture) {
        if (c == '#' || (c >= format.zeroCode && c <= format.zeroCode + 9)) {
            if (digit < fraction.length()) appendDigit();
            digit++;
        } else if (digit < fraction.length()) {
            utf8::unchecked::append(c, std::back_inserter(result));
        }
    }
    for (; digit < fraction.length(); digit++) appendDigit();
    return result;
}

std::string DateTimeUtils::getDateTimeFragment(int64_t millis, char component) {
    // Round down to the second, so that the milliseconds are not negative before
    // 1970. This doesn't use system_clock, whose range is only 1677 to 2262 if
    // it counts nanoseconds, or gmtime, which fails before 1970 on Windows.
    int64_t millisOfSecond = millis % 1000;
    if (millisOfSecond < 0) millisOfSecond += 1000;
    const int64_t seconds = (millis - millisOfSecond) / 1000;
    const int64_t days = seconds / 86400;
    std::tm date = {};
    date.tm_year = 70;
    date.tm_mday = 1 + static_cast<int>(days);
    date.tm_sec = static_cast<int>(seconds - days * 86400);
    timegm_utc(&date);  // normalizes the fields
    const std::tm* tm_date = &date;

    // An ISO week belongs to the year and to the month of its Thursday
    auto thursdayOfWeek = [&]() {
        std::tm thursday = date;
        thursday.tm_mday += 4 - (date.tm_wday == 0 ? 7 : date.tm_wday);
        timegm_utc(&thursday);
        return thursday;
    };

    std::string componentValue = "";
    switch (component) {
        case 'Y':  // year
            componentValue = std::to_string(tm_date->tm_year + 1900);

            break;
        case 'M':  // month in year (1-12)
            componentValue = std::to_string(tm_date->tm_mon + 1);
            break;
        case 'D':  // day in month (1-31)
            componentValue = std::to_string(tm_date->tm_mday);
            break;
        case 'd':  // day in year (1-366)
            componentValue = std::to_string(tm_date->tm_yday + 1);
            break;
        case 'F':  // day of week (1=Monday, 7=Sunday per ISO 8601)
            // tm_wday: 0=Sunday, 1=Monday, ..., 6=Saturday
            // ISO 8601: 1=Monday, 2=Tuesday, ..., 7=Sunday
            componentValue =
                std::to_string(tm_date->tm_wday == 0 ? 7 : tm_date->tm_wday);
            break;
        case 'W':  // ISO week number (1-53)
            componentValue = std::to_string(thursdayOfWeek().tm_yday / 7 + 1);
            break;
        case 'w':  // week in month (1-5)
            componentValue =
                std::to_string((thursdayOfWeek().tm_mday - 1) / 7 + 1);
            break;
        case 'X':  // ISO week-numbering year
            componentValue = std::to_string(thursdayOfWeek().tm_year + 1900);
            break;
        case 'x':  // ISO week-numbering month
            componentValue = std::to_string(thursdayOfWeek().tm_mon + 1);
            break;
        case 'H':  // hour in day (24 hours, 0-23)
            componentValue = std::to_string(tm_date->tm_hour);
            break;
        case 'h': {  // hour in day (12 hours, 1-12)
            int64_t hour = tm_date->tm_hour;
            if (hour > 12) {
                hour -= 12;
            } else if (hour == 0) {
                hour = 12;
            }
            componentValue = std::to_string(hour);
            break;
        }
        case 'P':  // am/pm indicator
            componentValue = tm_date->tm_hour < 12 ? "am" : "pm";
            break;
        case 'm':  // minute in hour (0-59)
            componentValue = std::to_string(tm_date->tm_min);
            break;
        case 's':  // second in minute (0-59)
            componentValue = std::to_string(tm_date->tm_sec);
            break;
        case 'f':  // milliseconds (0-999)
            componentValue = std::to_string(millisOfSecond);
            break;
        case 'Z':
        case 'z':
            // Timezone handling - will be handled in formatComponent
            break;
        case 'C':
            componentValue = "ISO";
            break;
        case 'E':
            componentValue = "ISO";
            break;
        default:
            // Unknown component
            break;
    }
    return componentValue;
}

bool DateTimeUtils::isType(int64_t type, int64_t mask) {
    return ((~type & mask) == 0) && (type & mask) != 0;
}

int64_t DateTimeUtils::getRegularRepeat(
    const std::vector<GroupingSeparator>& separators) {
    if (separators.empty()) {
        return 0;
    }

    // Check if all separators use the same character
    std::string sepChar = separators[0].character;
    for (size_t i = 1; i < separators.size(); i++) {
        if (separators[i].character != sepChar) {
            return 0;
        }
    }

    // Extract positions and find GCD (greatest common divisor)
    std::vector<int64_t> indexes;
    for (const auto& separator : separators) {
        indexes.push_back(separator.position);
    }

    // Calculate GCD of all positions
    int64_t factor = indexes[0];
    for (size_t i = 1; i < indexes.size(); i++) {
        factor = std::gcd(factor, indexes[i]);
    }

    // Check that there is a separator at every multiple of the factor
    const std::unordered_set<int64_t> positions(indexes.begin(), indexes.end());
    for (int64_t index = 1; index <= static_cast<int64_t>(indexes.size()); index++) {
        if (positions.count(index * factor) == 0) {
            return 0;
        }
    }

    return factor;
}

}  // namespace utils
}  // namespace jsonata