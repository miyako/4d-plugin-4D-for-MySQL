#include "placeholder_lexer.h"

#include <algorithm>

namespace fdm {

namespace {

bool is_ident_byte(unsigned char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '$' ||
           c >= 0x80;
}

// Skips a quoted region starting at sql[i] (the opening quote). Returns the
// index just past the closing quote, or sql.size() if unterminated.
std::size_t skip_quoted(const std::string& sql, std::size_t i, bool backslash_escapes) {
    const char q = sql[i];
    std::size_t n = sql.size();
    ++i;
    while (i < n) {
        char c = sql[i];
        if (backslash_escapes && c == '\\') {
            i += 2;
            continue;
        }
        if (c == q) {
            if (i + 1 < n && sql[i + 1] == q) {  // doubled quote
                i += 2;
                continue;
            }
            return i + 1;
        }
        ++i;
    }
    return n;
}

std::size_t skip_to_eol(const std::string& sql, std::size_t i) {
    std::size_t n = sql.size();
    while (i < n && sql[i] != '\n') ++i;
    return i;  // the newline itself is ordinary SQL
}

}  // namespace

LexResult rewrite_placeholders(const std::string& sql, const std::vector<std::string>& registered_keys) {
    LexResult result;

    std::vector<std::string> keys;
    for (const auto& k : registered_keys)
        if (!k.empty()) keys.push_back(k);
    // Longest first so that "%10" is preferred over "%1".
    std::sort(keys.begin(), keys.end(),
              [](const std::string& a, const std::string& b) { return a.size() > b.size(); });

    const std::size_t n = sql.size();
    result.sql.reserve(n);
    std::size_t i = 0;
    while (i < n) {
        const char c = sql[i];
        std::size_t end = i;

        if (c == '\'' || c == '"') {
            end = skip_quoted(sql, i, true);
        } else if (c == '`') {
            end = skip_quoted(sql, i, false);
        } else if (c == '#') {
            end = skip_to_eol(sql, i);
        } else if (c == '-' && i + 1 < n && sql[i + 1] == '-' &&
                   (i + 2 >= n || static_cast<unsigned char>(sql[i + 2]) <= ' ')) {
            end = skip_to_eol(sql, i);
        } else if (c == '/' && i + 1 < n && sql[i + 1] == '*') {
            std::size_t close = sql.find("*/", i + 2);
            end = (close == std::string::npos) ? n : close + 2;
        }

        if (end != i) {
            result.sql.append(sql, i, end - i);
            i = end;
            continue;
        }

        // Executable SQL: try to match a registered key here.
        const std::string* matched = nullptr;
        for (const auto& k : keys) {
            if (sql.compare(i, k.size(), k) != 0) continue;
            const auto first = static_cast<unsigned char>(k.front());
            const auto last = static_cast<unsigned char>(k.back());
            if (is_ident_byte(first) && i > 0 && is_ident_byte(static_cast<unsigned char>(sql[i - 1]))) continue;
            std::size_t after = i + k.size();
            if (is_ident_byte(last) && after < n && is_ident_byte(static_cast<unsigned char>(sql[after]))) continue;
            matched = &k;
            break;
        }
        if (matched) {
            result.sql.push_back('?');
            result.keys.push_back(*matched);
            i += matched->size();
        } else {
            result.sql.push_back(c);
            ++i;
        }
    }
    return result;
}

}  // namespace fdm
