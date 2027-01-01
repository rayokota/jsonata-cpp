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
#pragma once

#include <any>
#include <cstdint>
#include <ctime>
#include <functional>
#include <iterator>
#include <limits>
#include <memory>
#include <nlohmann/json.hpp>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace jsonata {

// UTC time conversion, like timegm: returns the seconds since the epoch and
// normalizes the fields of tm. It is computed here since timegm fails before
// 1900 on macOS, and _mkgmtime fails before 1970 on Windows.
static inline std::time_t timegm_utc(std::tm* tm) {
    const auto floorDiv = [](int64_t a, int64_t b) {
        return a / b - (a % b < 0 ? 1 : 0);
    };
    // Days from 1970-01-01 to the first of the month in the proleptic Gregorian
    // calendar, with years counted from March so that a leap day comes last
    const auto daysToMonth = [&](int64_t year, int64_t month) {
        const int64_t y = month < 2 ? year - 1 : year;
        const int64_t m = (month + 10) % 12;  // 0 is March
        return 365 * y + floorDiv(y, 4) - floorDiv(y, 100) + floorDiv(y, 400) +
               (153 * m + 2) / 5 - 719468;
    };

    const int64_t months = (int64_t{1900} + tm->tm_year) * 12 + tm->tm_mon;
    int64_t year = floorDiv(months, 12);
    int64_t month = months - year * 12;
    const int64_t time =
        (daysToMonth(year, month) + tm->tm_mday - 1) * 86400 +
        int64_t{3600} * tm->tm_hour + int64_t{60} * tm->tm_min + tm->tm_sec;

    // Normalize the fields. The estimated year is at most one off.
    const int64_t days = floorDiv(time, 86400);
    const int64_t secondOfDay = time - days * 86400;
    year = 1970 + floorDiv(days * 400, 146097);
    while (daysToMonth(year, 0) > days) year--;
    while (daysToMonth(year + 1, 0) <= days) year++;
    month = 11;
    while (daysToMonth(year, month) > days) month--;

    tm->tm_year = static_cast<int>(year - 1900);
    tm->tm_mon = static_cast<int>(month);
    tm->tm_mday = static_cast<int>(days - daysToMonth(year, month) + 1);
    tm->tm_hour = static_cast<int>(secondOfDay / 3600);
    tm->tm_min = static_cast<int>(secondOfDay / 60 % 60);
    tm->tm_sec = static_cast<int>(secondOfDay % 60);
    tm->tm_yday = static_cast<int>(days - daysToMonth(year, 0));
    tm->tm_wday = static_cast<int>(days + 4 - floorDiv(days + 4, 7) * 7);
    tm->tm_isdst = 0;
    return static_cast<std::time_t>(time);
}

// Forward declarations
class JFunction;
class JFunctionCallable;

class Utils {
  public:
    // Sentinel type to represent a JSON null literal (distinct from undefined)
    class NullValue {};

    // While a transform is evaluated, each object in the copy that it changes
    // has a hidden first entry with a value of this type, which tells equal
    // objects apart. Code that lists the entries of an object has to skip it,
    // and values that are passed to host code must not have it.
    struct ObjectId {
        uint64_t id;
        // The highest id of the objects in this object
        uint64_t last;
    };

    // Unified list type that can represent either a regular list or a range
    // (declared first for use in function signatures)
    class JList : public std::vector<std::any> {
      private:
        // Range-specific members
        int64_t range_start_ = 0;
        int64_t range_end_ = 0;
        bool is_range_ = false;

      public:
        // Regular list constructors
        JList() : std::vector<std::any>() {}
        JList(size_t capacity) : std::vector<std::any>() {
            this->reserve(capacity);
        }
        JList(const std::vector<std::any>& other)
            : std::vector<std::any>(other) {}
        JList(const JList& other);

        // Add initializer list constructor
        JList(std::initializer_list<std::any> init)
            : std::vector<std::any>(init),
              range_start_(0),
              range_end_(0),
              is_range_(false) {}

        // Range constructor
        JList(int64_t start, int64_t end);

        // JSONata specific flags
        bool sequence = false;
        bool outerWrapper = false;
        bool tupleStream = false;
        bool keepSingleton = false;
        bool cons = false;

        // Max number of items this list may hold, set by createSequence()
        // from the max sequence length guardrail. Growing beyond it throws
        // D2015.
        std::optional<int64_t> maxLength;

        // Growth methods that enforce maxLength. They hide all of
        // std::vector's push_back/insert overloads; the base ones aren't
        // brought in with a using-declaration, since the standard library's
        // range insert has extra template parameters (an input iterator
        // constraint) that would make calls ambiguous with the one below.
        void push_back(const std::any& value);
        void push_back(std::any&& value);
        std::vector<std::any>::iterator insert(
            std::vector<std::any>::const_iterator pos, const std::any& value);
        template <class InputIt>
        std::vector<std::any>::iterator insert(
            std::vector<std::any>::const_iterator pos, InputIt first,
            InputIt last) {
            if (!maxLength.has_value()) {
                return std::vector<std::any>::insert(pos, first, last);
            }
            if constexpr (std::is_base_of_v<
                              std::forward_iterator_tag,
                              typename std::iterator_traits<
                                  InputIt>::iterator_category>) {
                checkGrowth(static_cast<size_t>(std::distance(first, last)));
                return std::vector<std::any>::insert(pos, first, last);
            } else {
                // Counting would consume a single-pass iterator, so buffer
                // its items, checking the bound as they're read
                std::vector<std::any> items;
                for (; first != last; ++first) {
                    checkGrowth(items.size() + 1);
                    items.emplace_back(*first);
                }
                return std::vector<std::any>::insert(
                    pos, std::make_move_iterator(items.begin()),
                    std::make_move_iterator(items.end()));
            }
        }

        // Range detection
        bool isRange() const { return is_range_; }

        // Range-specific methods
        int64_t getRangeStart() const { return range_start_; }
        int64_t getRangeEnd() const { return range_end_; }

        // Override size() for ranges
        size_t size() const;

        // Override operator[] for ranges (const)
        std::any operator[](size_t index) const;

        // Provide non-const operator[] so assignments work; materialize ranges
        // on demand
        std::any& operator[](size_t index);

        // Override at() for ranges (const)
        std::any at(size_t index) const;

        // Provide non-const at() so assignments work; materialize ranges on
        // demand
        std::any& at(size_t index);

        // Override empty() for ranges
        bool empty() const;

        // Range iterator support
        class range_iterator {
          private:
            int64_t current_;

          public:
            range_iterator(int64_t val) : current_(val) {}
            std::any operator*() const;
            range_iterator& operator++();
            bool operator!=(const range_iterator& other) const;
            bool operator==(const range_iterator& other) const;
        };

        // For ranges, we need special iterator handling
        range_iterator range_begin() const;
        range_iterator range_end() const;

        // Simple solution: Override begin/end to materialize ranges when needed
        // for iteration This is simpler than complex custom iterators and
        // ensures compatibility
        using base_iterator = typename std::vector<std::any>::iterator;
        using base_const_iterator =
            typename std::vector<std::any>::const_iterator;

        // Override begin/end to handle ranges by materializing if needed
        base_iterator begin();
        base_iterator end();
        base_const_iterator begin() const;
        base_const_iterator end() const;
        base_const_iterator cbegin() const;
        base_const_iterator cend() const;

      private:
        // If this list represents a range, materialize it into a concrete
        // vector
        void materializeRangeIfNeeded();

        // Throws D2015 if adding count items would exceed maxLength
        void checkGrowth(size_t count) const;
    };

    // Type alias for backward compatibility
    using RangeList = JList;

    // Type checking utilities
    static bool isNumeric(const std::any& v);
    static bool isIntegral(const std::any& v);
    static bool isArrayOfStrings(const std::any& v);
    static bool isArrayOfNumbers(const std::any& v);
    static bool isFunction(const std::any& o);

    // Numeric coercions
    static int64_t toLong(const std::any& v);
    static double toDouble(const std::any& v);

    // General JSONata type checks (moved from Functions)
    static bool isPrimitive(const std::any& value);
    static bool isNumber(const std::any& value);
    static bool isString(const std::any& value);
    static bool isArray(const std::any& value);
    static bool isObject(const std::any& value);
    static bool isBoolean(const std::any& value);
    static bool isNull(const std::any& value);
    static bool isNullValue(const std::any& value);
    static std::optional<std::string> type(const std::any& value);

    // Sequence and list utilities
    static JList createSequence();
    static JList createSequence(const std::any& el);

    // The max sequence length guardrail of the evaluation running on this
    // thread (see Jsonata::evaluate), or std::nullopt for no limit
    static std::optional<int64_t> getMaxSequenceLength();
    // Sets the max sequence length for evaluations on this thread and
    // returns the previous one
    static std::optional<int64_t> setMaxSequenceLength(
        std::optional<int64_t> sequence);
    // Throws D2015 if a sequence of the given length would exceed the max
    // sequence length guardrail
    static void checkSequenceLength(int64_t length);

    // Utility functions
    static bool isSequence(const std::any& result);
    static std::any convertNumber(const std::any& n);
    static JList arrayify(const std::any& value);
    static void checkUrl(const std::string& str);
    static std::any convertValue(const std::any& val);
    static std::any convertNulls(const std::any& res);
    static void quote(const std::string& string, std::ostringstream& w);

    // The hidden entry of an object, see ObjectId
    static bool isObjectId(const std::any& value) {
        return value.type() == typeid(ObjectId);
    }
    // The id of an object, or nullptr
    static const ObjectId* objectId(
        const nlohmann::ordered_map<std::string, std::any>& object) {
        return object.empty() ? nullptr
                              : std::any_cast<ObjectId>(&object.front().second);
    }
    // The number of entries without the hidden one
    static size_t entryCount(
        const nlohmann::ordered_map<std::string, std::any>& object) {
        return object.size() - (objectId(object) ? 1 : 0);
    }
    // Gives each object in a value an id
    static void addObjectIds(std::any& value);
    static void removeObjectIds(std::any& value);
    static std::any withoutObjectIds(std::any value) {
        removeObjectIds(value);
        return value;
    }
    // Whether values on this thread can have objects with ids. Without
    // transforms, they don't have to be searched for them.
    static bool objectIdsUsed();
    static void setObjectIdsUsed(bool used);

    // Special values
    static const std::any NONE;
    static const std::any NULL_VALUE;

  private:
    static void convertNullsMap(std::any& res);
    static void convertNullsList(std::any& res);
    static void recurse(std::any& val);
};

}  // namespace jsonata
