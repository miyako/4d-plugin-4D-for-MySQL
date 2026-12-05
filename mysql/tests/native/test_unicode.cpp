#include "../../compatibility/unicode.h"
#include "test.h"

using namespace fdm;

TEST_CASE("unicode: ascii and empty round trip") {
    CHECK_EQ(utf16_to_utf8(u""), std::string());
    CHECK_EQ(utf8_to_utf16(std::string()).size(), 0u);
    CHECK(utf8_to_utf16("hello") == u"hello");
    CHECK_EQ(utf16_to_utf8(u"hello"), std::string("hello"));
}

TEST_CASE("unicode: Japanese, combining marks, supplementary plane") {
    const std::u16string jp = u"日本語テキスト";
    CHECK_EQ(utf16_to_utf8(jp), std::string("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE3\x83\x86\xE3\x82\xAD\xE3\x82\xB9\xE3\x83\x88"));
    CHECK(utf8_to_utf16(utf16_to_utf8(jp)) == jp);
    const std::u16string combining = u"é が";  // é (decomposed), が (decomposed)
    CHECK(utf8_to_utf16(utf16_to_utf8(combining)) == combining);
    const std::u16string emoji = u"\U0001F600\U00020BB7";  // 😀 and CJK Ext-B 𠮷
    CHECK_EQ(emoji.size(), 4u);
    CHECK_EQ(utf16_to_utf8(emoji), std::string("\xF0\x9F\x98\x80\xF0\xA0\xAE\xB7"));
    CHECK(utf8_to_utf16(utf16_to_utf8(emoji)) == emoji);
}

TEST_CASE("unicode: embedded NUL preserved by explicit length") {
    const char16_t data[] = {u'a', 0, u'b'};
    std::string s = utf16_to_utf8(data, 3);
    CHECK_EQ(s.size(), 3u);
    CHECK(s[1] == '\0');
    CHECK_EQ(utf8_to_utf16(s.data(), s.size()).size(), 3u);
}

TEST_CASE("unicode: unpaired surrogates become U+FFFD") {
    const char16_t lone_high[] = {0xD83D, u'x'};
    CHECK_EQ(utf16_to_utf8(lone_high, 2), std::string("\xEF\xBF\xBDx"));
    const char16_t lone_low[] = {0xDE00};
    CHECK_EQ(utf16_to_utf8(lone_low, 1), std::string("\xEF\xBF\xBD"));
    const char16_t high_at_end[] = {u'a', 0xD800};
    CHECK_EQ(utf16_to_utf8(high_at_end, 2), std::string("a\xEF\xBF\xBD"));
}

TEST_CASE("unicode: invalid UTF-8 becomes U+FFFD") {
    CHECK(utf8_to_utf16(std::string("a\xFF" "b")) == u"a�b");
    CHECK(utf8_to_utf16(std::string("\xC0\xAF")) == u"��");            // overlong lead is invalid
    CHECK(utf8_to_utf16(std::string("\xE0\x80\xAF")) == u"�");              // overlong 3-byte
    CHECK(utf8_to_utf16(std::string("\xED\xA0\x80")) == u"�");              // encoded surrogate
    CHECK(utf8_to_utf16(std::string("\xE6\x97")) == u"�");                  // truncated at end
    CHECK(utf8_to_utf16(std::string("\xE6\x97" "A")) == u"�A");             // interrupted
    CHECK(utf8_to_utf16(std::string("\xF4\x90\x80\x80")) == u"�");          // > U+10FFFF
}

TEST_CASE("unicode: long text round trip") {
    std::u16string big;
    for (int i = 0; i < 200000; ++i) big += (i % 3 == 0) ? u"\U0001F600" : u"あa";
    CHECK(utf8_to_utf16(utf16_to_utf8(big)) == big);
}
