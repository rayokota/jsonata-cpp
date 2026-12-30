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

// Derived from original JSONata4Java DateTimeUtils code under this license:
/*
 * (c) Copyright 2018, 2019 IBM Corporation
 * 1 New Orchard Road,
 * Armonk, New York, 10504-1722
 * United States
 * +1 914 499 1900
 * support: Nathaniel Mills wnm3@us.ibm.com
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
 *
 */
#pragma once

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace jsonata {
namespace utils {

class DateTimeUtils {
  public:
    // Number to words conversion
    static std::string numberToWords(double value, bool ordinal = false);
    static int64_t wordsToNumber(const std::string& text);
    // Reads a number in words, in any case. Returns NaN if it has other words.
    static double parseWords(const std::string& value);

    // Replaces the whitespace beyond ASCII that \s matches in JavaScript, such as
    // a non-breaking space, by a space
    static std::string normalizeSpaces(const std::string& text);

    // Roman numeral conversion
    static int64_t romanToDecimal(const std::string& roman);
    static std::string decimalToRoman(int64_t value);

    // Letter-based number conversion
    static int64_t lettersToDecimal(const std::string& letters, char aChar);
    static std::string decimalToLetters(double value, const std::string& aChar);

    // Integer formatting
    static std::string formatInteger(double value, const std::string& picture);

    // The value without the grouping separators and any ordinal suffix of a
    // decimal picture, and with its digits in ASCII. Returns nothing if the
    // picture is not decimal.
    static std::optional<std::string> toAsciiDigits(const std::string& value,
                                                    const std::string& picture);

    // Date/time formatting and parsing
    static std::string formatDateTime(int64_t millis,
                                      const std::string& picture = "",
                                      const std::string& timezone = "");
    static int64_t parseDateTime(const std::string& timestamp,
                              const std::string& picture);

    // Parses a signed UTC offset such as "-03:30", "+0530", "-05" or "+2" into
    // total minutes. The sign applies to the whole offset.
    static int64_t parseOffsetMinutes(const std::string& offset);

  private:
    // Enums
    enum class Formats { DECIMAL, LETTERS, ROMAN, WORDS, SEQUENCE };

    enum class TCase { UPPER, LOWER, TITLE };

    // Internal structures
    struct GroupingSeparator {
        int64_t position;
        std::string character;

        GroupingSeparator(int64_t pos, const std::string& ch)
            : position(pos), character(ch) {}
    };

    struct Format {
        std::string type = "integer";
        Formats primary = Formats::DECIMAL;
        TCase case_type = TCase::LOWER;
        bool ordinal = false;
        int64_t zeroCode = 0;
        int64_t mandatoryDigits = 0;
        int64_t optionalDigits = 0;
        int64_t parseWidth = 0;  // number of digits to parse, or 0 for any
        bool regular = false;
        std::vector<GroupingSeparator> groupingSeparators;
        std::string token;
    };

    struct RomanNumeral {
        int64_t value;
        std::string letters;

        RomanNumeral(int64_t val, const std::string& lett)
            : value(val), letters(lett) {}
        int64_t getValue() const { return value; }
        const std::string& getLetters() const { return letters; }
    };

    struct SpecPart {
        std::string type;
        std::string value;
        char component;
        std::pair<int64_t, int64_t> width;
        bool hasWidth = false;  // true even if both widths are *
        std::string presentation1;
        char presentation2;
        bool ordinal = false;
        TCase names;
        bool hasNameFormatting = false;  // Java equivalent of names != null
        bool hasIntegerFormat = false;   // Java: integerFormat != null
        Format integerFormat;
        int64_t n;

        SpecPart(const std::string& t, const std::string& v)
            : type(t),
              value(v),
              component(0),
              width({-1, -1}),
              presentation2(0),
              names(TCase::LOWER),
              n(0) {}
        SpecPart(const std::string& t, char c)
            : type(t),
              value(""),
              component(c),
              width({-1, -1}),
              presentation2(0),
              names(TCase::LOWER),
              n(0) {}
    };

    struct PictureFormat {
        std::string type;
        std::vector<SpecPart> parts;

        PictureFormat(const std::string& t) : type(t) {}
        void addLiteral(const std::string& picture, int64_t start, int64_t end);
    };

    // Matches one part of a picture in a timestamp
    struct MatcherPart {
        enum class Kind {
            LITERAL,   // the given text
            CHARS,     // a run of characters, such as digits or letters
            WORDS,     // a number in words
            TIMEZONE,  // a UTC offset
        };
        Kind kind = Kind::CHARS;
        char component = 0;
        std::string literal;     // in upper case
        std::string chars;       // the characters of the run, in upper case
        int64_t width = 0;       // the exact length of the run, or 0 for any
        bool ordinal = false;    // the run is followed by th, st, nd or rd
        std::string prefix;      // "GMT", or empty
        std::string separator;   // between the hours and minutes, or empty
        bool minutes = false;    // the run can be followed by a colon and minutes
        bool utcMarker = false;  // "Z" also matches
        // The value of the matched text, or nothing for an unknown name. Not
        // set for a literal.
        std::function<std::optional<double>(const std::string&)> parse;
    };

    // Static data arrays
    static const std::vector<std::string> few;
    static const std::vector<std::string> ordinals;
    static const std::vector<std::string> decades;
    static const std::vector<std::string> magnitudes;
    static const std::vector<std::string> days;
    static const std::vector<std::string> months;
    static const std::vector<RomanNumeral> romanNumerals;
    static const std::vector<int64_t> decimalGroups;

    // Static maps
    static const std::unordered_map<std::string, int64_t> wordValues;
    static const std::unordered_map<std::string, int64_t> wordValuesLong;
    static const std::unordered_map<std::string, int64_t> romanValues;
    static const std::unordered_map<std::string, std::string> suffix123;
    static const std::unordered_map<char, std::string>
        defaultPresentationModifiers;

    // Static helper functions
    static std::string lookup(double num, bool prev, bool ord);
    static std::string formatInteger(double value, const Format& format);
    static Format analyseIntegerPicture(const std::string& picture);
    static int64_t getRegularRepeat(
        const std::vector<GroupingSeparator>& separators);
    static PictureFormat analyseDateTimePicture(const std::string& picture);
    static int64_t parseWidth(const std::string& wm);
    static std::string formatComponent(int64_t millis,
                                       const SpecPart& markerSpec,
                                       int64_t offsetHours,
                                       int64_t offsetMinutes);
    static std::string formatFractionalSeconds(int64_t millis,
                                               const SpecPart& markerSpec);
    static std::string getDateTimeFragment(int64_t millis, char component);
    static std::pair<int64_t, int64_t> fractionalSecondsDigits(
        const SpecPart& markerSpec);
    static MatcherPart createMatcherPart(const SpecPart& part);
    static std::optional<std::vector<std::string>> matchParts(
        const std::vector<MatcherPart>& parts, const std::string& timestamp);
    static double parseOffset(const std::string& value,
                              const MatcherPart& part);
    static bool isType(int64_t type, int64_t mask);

    // Static initialization helpers
    static std::vector<std::string> createNumberWords();
    static std::unordered_map<std::string, int64_t> createWordValues();
    static std::unordered_map<std::string, int64_t> createWordValuesLong();
    static std::unordered_map<std::string, int64_t> createRomanValues();
    static std::unordered_map<std::string, std::string> createSuffixMap();
    static std::unordered_map<char, std::string>
    createDefaultPresentationModifiers();
};

}  // namespace utils
}  // namespace jsonata
