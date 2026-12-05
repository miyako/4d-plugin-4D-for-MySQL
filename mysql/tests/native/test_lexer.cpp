#include "../../compatibility/placeholder_lexer.h"
#include "test.h"

using namespace fdm;

namespace {
std::string keys_of(const LexResult& r) {
    std::string s;
    for (auto& k : r.keys) s += k + ",";
    return s;
}
}  // namespace

TEST_CASE("lexer: basic replacement in order, repeated key") {
    auto r = rewrite_placeholders("SELECT * FROM t WHERE a=%1 AND b=%2 OR c=%1", {"%1", "%2"});
    CHECK_EQ(r.sql, std::string("SELECT * FROM t WHERE a=? AND b=? OR c=?"));
    CHECK_EQ(keys_of(r), std::string("%1,%2,%1,"));
}

TEST_CASE("lexer: longest key wins and boundary rules") {
    auto r = rewrite_placeholders("VALUES (%1, %10, %100)", {"%1", "%10"});
    CHECK_EQ(r.sql, std::string("VALUES (?, ?, %100)"));
    CHECK_EQ(keys_of(r), std::string("%1,%10,"));
    auto w = rewrite_placeholders("SELECT width, id FROM t WHERE id = id", {"id"});
    CHECK_EQ(w.sql, std::string("SELECT width, ? FROM t WHERE ? = ?"));
    auto x = rewrite_placeholders("a=%1x", {"%1"});
    CHECK_EQ(x.sql, std::string("a=%1x"));
}

TEST_CASE("lexer: no replacement inside literals and identifiers") {
    auto r = rewrite_placeholders("SELECT '%1', \"%1\", `%1`, %1 FROM t", {"%1"});
    CHECK_EQ(r.sql, std::string("SELECT '%1', \"%1\", `%1`, ? FROM t"));
    CHECK_EQ(r.keys.size(), 1u);
}

TEST_CASE("lexer: escapes and doubled quotes inside literals") {
    auto r = rewrite_placeholders("SELECT 'it''s %1', 'a\\'%1', \"x\"\"%1\", `a``%1` , %1", {"%1"});
    CHECK_EQ(r.sql, std::string("SELECT 'it''s %1', 'a\\'%1', \"x\"\"%1\", `a``%1` , ?"));
}

TEST_CASE("lexer: comments") {
    auto r = rewrite_placeholders("SELECT %1 -- %1\n, %1 # %1\n, /* %1 */ %1 /*! %1 */", {"%1"});
    CHECK_EQ(r.sql, std::string("SELECT ? -- %1\n, ? # %1\n, /* %1 */ ? /*! %1 */"));
    // "--" not followed by whitespace is the minus operator twice, not a comment.
    auto m = rewrite_placeholders("SELECT 1--%1", {"%1"});
    CHECK_EQ(m.sql, std::string("SELECT 1--?"));
    auto e = rewrite_placeholders("SELECT %1 --", {"%1"});
    CHECK_EQ(e.sql, std::string("SELECT ? --"));
}

TEST_CASE("lexer: unterminated literal and comment swallow the rest") {
    auto r = rewrite_placeholders("SELECT %1, 'abc %1", {"%1"});
    CHECK_EQ(r.sql, std::string("SELECT ?, 'abc %1"));
    auto c = rewrite_placeholders("SELECT %1 /* %1", {"%1"});
    CHECK_EQ(c.sql, std::string("SELECT ? /* %1"));
}

TEST_CASE("lexer: unregistered and malformed placeholders are left alone") {
    auto r = rewrite_placeholders("SELECT %3, %, %%1", {"%1"});
    CHECK_EQ(r.sql, std::string("SELECT %3, %, %?"));
    auto none = rewrite_placeholders("SELECT %1", {});
    CHECK_EQ(none.sql, std::string("SELECT %1"));
    auto empty_key = rewrite_placeholders("SELECT 1", {""});
    CHECK_EQ(empty_key.sql, std::string("SELECT 1"));
}

TEST_CASE("lexer: SQL-looking registered key text is not interpreted") {
    // Values never pass through the lexer; only keys do.
    auto r = rewrite_placeholders("INSERT INTO t VALUES (:name)", {":name"});
    CHECK_EQ(r.sql, std::string("INSERT INTO t VALUES (?)"));
}

TEST_CASE("lexer: non-ASCII SQL and keys") {
    auto r = rewrite_placeholders("SELECT 名前 FROM 表 WHERE 名前=%1", {"%1"});
    CHECK_EQ(r.sql, std::string("SELECT 名前 FROM 表 WHERE 名前=?"));
    auto k = rewrite_placeholders("WHERE a=値 AND b=値値", {"値"});
    CHECK_EQ(k.sql, std::string("WHERE a=? AND b=値値"));
}
