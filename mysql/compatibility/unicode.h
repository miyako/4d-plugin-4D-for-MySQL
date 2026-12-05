// UTF-16 <-> UTF-8 conversion for the 4D boundary.
//
// 4D passes text as UTF-16 code units (PA_Unichar, 16-bit). The plugin keeps
// text as UTF-8 internally and on the MySQL wire (utf8mb4). These helpers are
// locale-independent, use explicit lengths (embedded U+0000 is preserved) and
// replace malformed input (unpaired surrogates, invalid UTF-8) with U+FFFD.
#ifndef FOURD_MYSQL_UNICODE_H
#define FOURD_MYSQL_UNICODE_H

#include <cstddef>
#include <string>

namespace fdm {

std::string utf16_to_utf8(const char16_t* data, std::size_t length);
std::string utf16_to_utf8(const std::u16string& s);

std::u16string utf8_to_utf16(const char* data, std::size_t length);
std::u16string utf8_to_utf16(const std::string& s);

}  // namespace fdm

#endif
