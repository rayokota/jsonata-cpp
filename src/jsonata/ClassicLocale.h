/**
 * jsonata-cpp is the JSONata C++ reference port
 *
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
#pragma once

// The program that uses this library can set a locale, with std::setlocale() or
// std::locale::global(), that has other decimal points, digit grouping or case
// rules. The results of an expression must not depend on it, so use these
// instead of the standard functions that follow the locale.

#include <cerrno>
#include <clocale>
#include <cstdlib>
#include <locale>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <string>

#if defined(__APPLE__) || defined(__FreeBSD__)
#include <xlocale.h>
#endif

namespace jsonata {

// std::ostringstream and std::istringstream in the "C" locale
class ClassicOStringStream : public std::ostringstream {
   public:
    ClassicOStringStream() { imbue(std::locale::classic()); }
};

class ClassicIStringStream : public std::istringstream {
   public:
    explicit ClassicIStringStream(const std::string& text)
        : std::istringstream(text) {
        imbue(std::locale::classic());
    }
};

// std::strtod in the "C" locale
inline double classicStrtod(const char* text, char** end) {
#if defined(_WIN32)
    static const _locale_t locale = _create_locale(LC_ALL, "C");
    return _strtod_l(text, end, locale);
#else
    static const locale_t locale =
        newlocale(LC_ALL_MASK, "C", static_cast<locale_t>(nullptr));
    return strtod_l(text, end, locale);
#endif
}

// std::stod in the "C" locale
inline double classicStod(const std::string& text, size_t* length = nullptr) {
    const char* start = text.c_str();
    char* end = nullptr;
    const int savedErrno = errno;
    errno = 0;
    const double number = classicStrtod(start, &end);
    const bool outOfRange = errno == ERANGE;
    errno = savedErrno;
    if (end == start) throw std::invalid_argument("not a number");
    if (outOfRange) throw std::out_of_range("number out of range");
    if (length) *length = static_cast<size_t>(end - start);
    return number;
}

// The regular expression in the "C" locale, for \s, \w and ignoring case
inline std::regex classicRegex(const std::string& pattern,
                               std::regex_constants::syntax_option_type options =
                                   std::regex_constants::ECMAScript) {
    std::regex regex;
    regex.imbue(std::locale::classic());
    regex.assign(pattern, options);
    return regex;
}

// Changes the case of the ASCII letters. Other characters stay as they are.
inline char toAsciiLower(char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

inline char toAsciiUpper(char c) {
    return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
}

inline std::string toAsciiLower(std::string text) {
    for (char& c : text) c = toAsciiLower(c);
    return text;
}

inline std::string toAsciiUpper(std::string text) {
    for (char& c : text) c = toAsciiUpper(c);
    return text;
}

}  // namespace jsonata
