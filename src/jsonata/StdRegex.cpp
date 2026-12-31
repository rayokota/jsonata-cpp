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
#include "jsonata/StdRegex.h"
#include "ClassicLocale.h"

namespace jsonata {

namespace {

std::regex_constants::syntax_option_type toSyntaxOptions(RegexFlags flags) {
    auto options = std::regex_constants::ECMAScript;
    if (flags.caseInsensitive) {
        options |= std::regex_constants::icase;
    }
    // Note: the 'm' (multiline) flag is intentionally not translated here,
    // preserving jsonata-cpp's pre-existing std::regex behavior exactly.
    // RegexFlags.multiline is still populated for custom engines that do
    // want to honor it.
    return options;
}

// The pattern with each ^ (other than in [^...]) replaced by one that never
// matches
std::string withoutStartAnchors(const std::string& pattern) {
    std::string result;
    bool inClass = false;
    for (size_t i = 0; i < pattern.size(); i++) {
        const char c = pattern[i];
        if (c == '^' && !inClass) {
            result += "(?:(?=a)(?!a))";
            continue;
        }
        result += c;
        if (c == '\\' && i + 1 < pattern.size()) {
            result += pattern[++i];  // the escaped character
        } else if (inClass) {
            // the ] of [:alpha:], [.a.] or [=a=] doesn't end the class
            if (c == '[' && i + 1 < pattern.size() &&
                std::string(":.=").find(pattern[i + 1]) != std::string::npos) {
                const size_t end =
                    pattern.find(std::string{pattern[i + 1], ']'}, i + 2);
                if (end != std::string::npos) {
                    result += pattern.substr(i + 1, end + 1 - i);
                    i = end + 1;
                    continue;
                }
            }
            inClass = c != ']';
        } else {
            inClass = c == '[';
        }
    }
    return result;
}

}  // namespace

StdRegex::StdRegex(const std::string& pattern, RegexFlags flags)
    : regex_(classicRegex(pattern, toSyntaxOptions(flags))) {
    const std::string resumePattern = withoutStartAnchors(pattern);
    if (resumePattern != pattern) {
        resumeRegex_ = classicRegex(resumePattern, toSyntaxOptions(flags));
    }
}

RegexMatch StdRegex::toRegexMatch(const std::smatch& m) {
    RegexMatch result;
    result.text = m.str();
    result.position = static_cast<size_t>(m.position());
    result.length = static_cast<size_t>(m.length());
    for (size_t g = 1; g < m.size(); ++g) {
        if (m[g].matched) {
            result.groups.push_back(m[g].str());
        } else {
            result.groups.push_back(std::nullopt);
        }
    }
    return result;
}

bool StdRegex::test(const std::string& str) const {
    return std::regex_search(str, regex_);
}

std::optional<RegexMatch> StdRegex::findFirst(const std::string& str, size_t pos) const {
    if (pos > str.size()) {
        return std::nullopt;
    }
    std::smatch m;
    auto begin = str.cbegin() + static_cast<std::string::difference_type>(pos);
    // When resuming from a non-zero offset, tell std::regex there is a real
    // preceding character (match_prev_avail) and that `begin` isn't the true
    // start of input (match_not_bol), so ^ and word-boundary constructs are
    // evaluated relative to the whole string, not to `pos` -- matching what
    // std::sregex_iterator does internally between successive matches.
    auto flags = std::regex_constants::match_default;
    if (pos > 0) {
        flags |= std::regex_constants::match_not_bol |
                 std::regex_constants::match_prev_avail;
    }
    // match_not_bol is ignored together with match_prev_avail, and then some
    // standard libraries let ^ match at `pos`
    const std::regex& regex =
        pos > 0 && resumeRegex_ ? *resumeRegex_ : regex_;
    if (!std::regex_search(begin, str.cend(), m, regex, flags)) {
        return std::nullopt;
    }
    RegexMatch result = toRegexMatch(m);
    result.position += pos;
    return result;
}

std::vector<RegexMatch> StdRegex::findAll(const std::string& str) const {
    std::vector<RegexMatch> results;
    std::sregex_iterator it(str.begin(), str.end(), regex_);
    std::sregex_iterator end;
    for (; it != end; ++it) {
        results.push_back(toRegexMatch(*it));
    }
    return results;
}

std::vector<std::string> StdRegex::split(const std::string& str) const {
    std::vector<std::string> results;
    // Not std::sregex_token_iterator, which leaves out an empty last segment
    size_t start = 0;
    std::sregex_iterator end;
    for (std::sregex_iterator it(str.begin(), str.end(), regex_); it != end;
         ++it) {
        const auto position = static_cast<size_t>(it->position());
        results.push_back(str.substr(start, position - start));
        start = position + static_cast<size_t>(it->length());
    }
    results.push_back(str.substr(start));
    return results;
}

RegexEngine defaultRegexEngine() {
    return [](const std::string& pattern, RegexFlags flags) -> std::shared_ptr<IRegex> {
        return std::make_shared<StdRegex>(pattern, flags);
    };
}

}  // namespace jsonata
