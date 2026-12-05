#include "../../compatibility/value_conversion.h"
#include "test.h"

using namespace fdm;

TEST_CASE("conversion: Integer range and overflow") {
    int32_t v = 99;
    CHECK(to_int16(false, "32767", v) == Conv::ok); CHECK_EQ(v, 32767);
    CHECK(to_int16(false, "-32768", v) == Conv::ok); CHECK_EQ(v, -32768);
    CHECK(to_int16(false, "32768", v) == Conv::overflow); CHECK_EQ(v, 0);
    CHECK(to_int16(false, "-32769", v) == Conv::overflow);
    CHECK(to_int16(false, " 42 ", v) == Conv::ok); CHECK_EQ(v, 42);
    CHECK(to_int16(false, "+7", v) == Conv::ok); CHECK_EQ(v, 7);
}

TEST_CASE("conversion: Longint range, unsigned and BIGINT overflow") {
    int32_t v = 0;
    CHECK(to_int32(false, "2147483647", v) == Conv::ok); CHECK_EQ(v, 2147483647);
    CHECK(to_int32(false, "-2147483648", v) == Conv::ok); CHECK_EQ(v, (-2147483647 - 1));
    CHECK(to_int32(false, "2147483648", v) == Conv::overflow);
    CHECK(to_int32(false, "4294967295", v) == Conv::overflow);            // INT UNSIGNED max
    CHECK(to_int32(false, "18446744073709551615", v) == Conv::overflow);  // BIGINT UNSIGNED max
    CHECK(to_int32(false, "0000000000000000000001", v) == Conv::ok); CHECK_EQ(v, 1);
}

TEST_CASE("conversion: decimals truncate toward zero, then range-check") {
    int32_t v = 0;
    CHECK(to_int32(false, "12.9", v) == Conv::ok); CHECK_EQ(v, 12);
    CHECK(to_int32(false, "-12.9", v) == Conv::ok); CHECK_EQ(v, -12);
    CHECK(to_int32(false, "1e3", v) == Conv::ok); CHECK_EQ(v, 1000);
    CHECK(to_int32(false, "3e9", v) == Conv::overflow);
    CHECK(to_int16(false, "32767.99", v) == Conv::ok); CHECK_EQ(v, 32767);
}

TEST_CASE("conversion: NULL and malformed numbers") {
    int32_t v = 5;
    double d = 5;
    CHECK(to_int32(true, "", v) == Conv::null_value); CHECK_EQ(v, 0);
    CHECK(to_double(true, "", d) == Conv::null_value); CHECK_EQ(d, 0.0);
    CHECK(to_int32(false, "", v) == Conv::invalid);
    CHECK(to_int32(false, "abc", v) == Conv::invalid);
    CHECK(to_int32(false, "12abc", v) == Conv::invalid);
    CHECK(to_int32(false, "1,5", v) == Conv::invalid);
    CHECK(to_double(false, "-", d) == Conv::invalid);
    CHECK(to_double(false, "1e", d) == Conv::invalid);
    CHECK(to_double(false, ".", d) == Conv::invalid);
    CHECK(to_double(false, "nan", d) == Conv::invalid);
}

TEST_CASE("conversion: Real parsing is locale independent") {
    double d = 0;
    CHECK(to_double(false, "3.25", d) == Conv::ok); CHECK_EQ(d, 3.25);
    CHECK(to_double(false, "-0.5", d) == Conv::ok); CHECK_EQ(d, -0.5);
    CHECK(to_double(false, ".5", d) == Conv::ok); CHECK_EQ(d, 0.5);
    CHECK(to_double(false, "1.7976931348623157e308", d) == Conv::ok);
    CHECK(to_double(false, "1e400", d) == Conv::overflow);
    CHECK(to_double(false, "1e-400", d) == Conv::ok); CHECK_EQ(d, 0.0);
    // DECIMAL(65,30) beyond double precision: nearest double, not an error.
    CHECK(to_double(false, "12345678901234567890.123456789012345678901234567890", d) == Conv::ok);
    CHECK_EQ(d, 12345678901234567890.0);  // the literal rounds to the same nearest double
}

TEST_CASE("conversion: dates") {
    DateParts p;
    CHECK(to_date(false, "2024-02-29", p) == Conv::ok);
    CHECK_EQ(p.day, 29); CHECK_EQ(p.month, 2); CHECK_EQ(p.year, 2024);
    CHECK(to_date(false, "1999-12-31 23:59:58", p) == Conv::ok);
    CHECK_EQ(p.day, 31); CHECK_EQ(p.month, 12); CHECK_EQ(p.year, 1999);
    CHECK(to_date(false, "2020-01-02 03:04:05.123456", p) == Conv::ok);
    CHECK_EQ(p.day, 2);
    CHECK(to_date(false, "0000-00-00", p) == Conv::ok);
    CHECK_EQ(p.day, 0); CHECK_EQ(p.month, 0); CHECK_EQ(p.year, 0);
    CHECK(to_date(false, "0000-00-00 00:00:00", p) == Conv::ok);
    CHECK(to_date(true, "", p) == Conv::null_value);
    CHECK(to_date(false, "12:00:00", p) == Conv::invalid);
    CHECK(to_date(false, "2020-13-01", p) == Conv::invalid);
    CHECK(to_date(false, "2020-1-1", p) == Conv::invalid);
    CHECK(to_date(false, "not a date", p) == Conv::invalid);
    CHECK(to_date(false, "2020-01-01 25:00:00", p) == Conv::invalid);
}

TEST_CASE("conversion: times") {
    TimeParts t;
    CHECK(to_time(false, "12:34:56", t) == Conv::ok);
    CHECK_EQ(t.hour, 12); CHECK_EQ(t.minute, 34); CHECK_EQ(t.second, 56);
    CHECK(to_time(false, "838:59:59", t) == Conv::ok); CHECK_EQ(t.hour, 838);
    CHECK(to_time(false, "-01:30:15", t) == Conv::ok);
    CHECK_EQ(t.hour, -1); CHECK_EQ(t.minute, -30); CHECK_EQ(t.second, -15);
    CHECK(to_time(false, "10:00:00.999999", t) == Conv::ok); CHECK_EQ(t.second, 0);
    CHECK(to_time(false, "2021-06-07 08:09:10", t) == Conv::ok);
    CHECK_EQ(t.hour, 8); CHECK_EQ(t.minute, 9); CHECK_EQ(t.second, 10);
    CHECK(to_time(false, "2021-06-07", t) == Conv::invalid);
    CHECK(to_time(false, "12:60:00", t) == Conv::invalid);
    CHECK(to_time(false, "12:00", t) == Conv::invalid);
    CHECK(to_time(true, "", t) == Conv::null_value);
}
