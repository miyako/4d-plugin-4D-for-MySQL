// SQL-aware placeholder lexer.
//
// The 2004 API registers typed values under caller-chosen keys (typically
// "%1", "%2", ...) and then refers to those keys in SQL passed to
// MySQL_Select / MySQL_Execute. This lexer finds occurrences of the
// registered keys in executable SQL only and rewrites each occurrence as a
// prepared-statement marker "?". Keys are never recognised inside:
//
//   'single-quoted literals'   (backslash escapes and '' doubling)
//   "double-quoted literals"   (backslash escapes and "" doubling)
//   `backtick identifiers`     (`` doubling)
//   -- line comments           (MySQL requires whitespace/control after --)
//   # line comments
//   /* block comments */       (including MySQL /*! executable */ comments)
//
// Matching rules:
//   * Longest registered key wins at a position ("%10" before "%1").
//   * If a key begins (ends) with an identifier character [A-Za-z0-9_$] or a
//     non-ASCII byte, the preceding (following) SQL character must not be one;
//     so "%1" is not found inside "%10" and a key "id" is not found inside
//     "width".
//   * Text that looks like a placeholder but is not registered is left
//     unchanged (the server then reports it, typically as a syntax error).
#ifndef FOURD_MYSQL_PLACEHOLDER_LEXER_H
#define FOURD_MYSQL_PLACEHOLDER_LEXER_H

#include <string>
#include <vector>

namespace fdm {

struct LexResult {
    std::string sql;                  // SQL with "?" markers
    std::vector<std::string> keys;    // key bound to each marker, left to right
};

LexResult rewrite_placeholders(const std::string& sql, const std::vector<std::string>& registered_keys);

}  // namespace fdm

#endif
