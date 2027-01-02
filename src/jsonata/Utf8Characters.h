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

// The unchecked functions of utfcpp trust the first byte of a character, and read
// past the end of a string that stops inside one. Strings can contain invalid
// UTF-8, for example from $base64decode, so use these to go through them.

#include <utf8.h>

#include <cstddef>
#include <cstdint>
#include <string>

namespace jsonata {

// The number of bytes of the character at pos, which has to be inside the
// string, or 0 if its bytes are not a complete character. Surrogates are
// accepted, as JSONata strings can contain them.
inline size_t utf8CharacterLength(const std::string& text, size_t pos) {
    const size_t length = static_cast<size_t>(
        utf8::internal::sequence_length(text.begin() + static_cast<std::ptrdiff_t>(pos)));
    if (length > text.length() - pos) return 0;
    for (size_t i = 1; i < length; i++) {
        if (!utf8::internal::is_trail(text[pos + i])) return 0;
    }
    return length;
}

// The position after a number of characters, starting at pos, or the end of the
// string if it has fewer. A byte that is not part of a complete character counts
// as one.
inline size_t utf8Advance(const std::string& text, size_t pos, int64_t count) {
    for (; count > 0 && pos < text.length(); count--) {
        const size_t length = utf8CharacterLength(text, pos);
        pos += length > 0 ? length : 1;
    }
    return pos;
}

// The number of characters, counted like utf8Advance
inline int64_t utf8Count(const std::string& text) {
    int64_t count = 0;
    for (size_t pos = 0; pos < text.length(); count++) {
        pos = utf8Advance(text, pos, 1);
    }
    return count;
}

}  // namespace jsonata
