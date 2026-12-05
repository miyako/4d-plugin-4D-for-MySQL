// Conversion of result cells to 4D values.
//
// Every result cell reaches this layer as raw bytes in MySQL's textual
// representation (text protocol, or binary protocol fetched into string
// buffers), plus a NULL flag. Conversions are locale-independent and never
// silently truncate out-of-range integers.
#ifndef FOURD_MYSQL_VALUE_CONVERSION_H
#define FOURD_MYSQL_VALUE_CONVERSION_H

#include <cstdint>
#include <string>

namespace fdm {

enum class Conv {
    ok,
    null_value,   // SQL NULL: the empty value of the type is returned
    invalid,      // not a number / not a date / not a time
    overflow,     // numeric value outside the target range
};

// Integer: 4D Integer range (-32768..32767). Longint: 32-bit signed.
// Decimal or exponent forms are truncated toward zero, then range-checked.
Conv to_int16(bool is_null, const std::string& bytes, int32_t& out);
Conv to_int32(bool is_null, const std::string& bytes, int32_t& out);
// Real: nearest IEEE-754 double. Values beyond double range -> overflow.
Conv to_double(bool is_null, const std::string& bytes, double& out);

struct DateParts {
    int32_t day = 0;
    int32_t month = 0;
    int32_t year = 0;
};
struct TimeParts {
    int32_t hour = 0;
    int32_t minute = 0;
    int32_t second = 0;
};

// Accepts DATE "YYYY-MM-DD" and DATETIME/TIMESTAMP "YYYY-MM-DD HH:MM:SS[.f]".
// The zero date "0000-00-00" yields 0/0/0 with Conv::ok (4D's empty date).
Conv to_date(bool is_null, const std::string& bytes, DateParts& out);
// Accepts TIME "[-]H+:MM:SS[.f]" and DATETIME/TIMESTAMP (time part).
// Fractional seconds are truncated. A negative TIME gives all three
// components the sign (e.g. "-01:30:15" -> -1, -30, -15).
Conv to_time(bool is_null, const std::string& bytes, TimeParts& out);

}  // namespace fdm

#endif
