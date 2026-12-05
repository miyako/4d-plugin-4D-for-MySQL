#include "value_conversion.h"

#include <cmath>
#include <limits>
#include <locale>
#include <sstream>

namespace fdm {

namespace {

bool is_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }

std::string trim(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && is_space(s[b])) ++b;
    while (e > b && is_space(s[e - 1])) --e;
    return s.substr(b, e - b);
}

bool is_digit(char c) { return c >= '0' && c <= '9'; }

// Strict decimal number grammar: [+-]? (digits [. digits?] | . digits) ([eE][+-]?digits)?
bool is_number_syntax(const std::string& s, bool& is_plain_integer) {
    std::size_t i = 0, n = s.size();
    if (i < n && (s[i] == '+' || s[i] == '-')) ++i;
    std::size_t int_digits = 0, frac_digits = 0;
    while (i < n && is_digit(s[i])) { ++i; ++int_digits; }
    bool has_point = false, has_exp = false;
    if (i < n && s[i] == '.') {
        has_point = true;
        ++i;
        while (i < n && is_digit(s[i])) { ++i; ++frac_digits; }
    }
    if (int_digits + frac_digits == 0) return false;
    if (i < n && (s[i] == 'e' || s[i] == 'E')) {
        has_exp = true;
        ++i;
        if (i < n && (s[i] == '+' || s[i] == '-')) ++i;
        std::size_t exp_digits = 0;
        while (i < n && is_digit(s[i])) { ++i; ++exp_digits; }
        if (exp_digits == 0) return false;
    }
    is_plain_integer = !has_point && !has_exp;
    return i == n;
}

bool parse_double_c_locale(const std::string& s, double& out) {
    std::istringstream in(s);
    in.imbue(std::locale::classic());
    in >> out;
    return !in.fail();
}

Conv to_integer(bool is_null, const std::string& bytes, int64_t lo, int64_t hi, int32_t& out) {
    out = 0;
    if (is_null) return Conv::null_value;
    std::string s = trim(bytes);
    bool plain = false;
    if (!is_number_syntax(s, plain)) return Conv::invalid;
    if (plain) {
        // Exact integer path: accumulate with an overflow guard.
        std::size_t i = 0;
        bool neg = false;
        if (s[i] == '+' || s[i] == '-') { neg = s[i] == '-'; ++i; }
        int64_t value = 0;
        for (; i < s.size(); ++i) {
            value = value * 10 + (s[i] - '0');
            if (value > hi + 1) return Conv::overflow;  // also bounds |lo| = hi + 1
        }
        if (neg) value = -value;
        if (value < lo || value > hi) return Conv::overflow;
        out = static_cast<int32_t>(value);
        return Conv::ok;
    }
    double d = 0;
    if (!parse_double_c_locale(s, d) || !std::isfinite(d)) return Conv::overflow;
    d = std::trunc(d);
    if (d < static_cast<double>(lo) || d > static_cast<double>(hi)) return Conv::overflow;
    out = static_cast<int32_t>(d);
    return Conv::ok;
}

// Reads exactly `count` digits at s[i].
bool read_fixed(const std::string& s, std::size_t& i, std::size_t count, int32_t& out) {
    if (i + count > s.size()) return false;
    int32_t v = 0;
    for (std::size_t k = 0; k < count; ++k) {
        if (!is_digit(s[i + k])) return false;
        v = v * 10 + (s[i + k] - '0');
    }
    out = v;
    i += count;
    return true;
}

bool parse_hms(const std::string& s, std::size_t i, bool allow_long_hours, TimeParts& t) {
    std::size_t start = i;
    int64_t h = 0;
    while (i < s.size() && is_digit(s[i])) {
        h = h * 10 + (s[i] - '0');
        if (h > 100000) return false;
        ++i;
    }
    std::size_t hdigits = i - start;
    if (hdigits == 0 || (!allow_long_hours && hdigits != 2)) return false;
    if (i >= s.size() || s[i] != ':') return false;
    ++i;
    int32_t m = 0, sec = 0;
    if (!read_fixed(s, i, 2, m)) return false;
    if (i >= s.size() || s[i] != ':') return false;
    ++i;
    if (!read_fixed(s, i, 2, sec)) return false;
    if (i < s.size()) {
        if (s[i] != '.') return false;
        ++i;
        if (i >= s.size()) return false;
        while (i < s.size()) {
            if (!is_digit(s[i])) return false;
            ++i;
        }
    }
    if (m > 59 || sec > 59) return false;
    t.hour = static_cast<int32_t>(h);
    t.minute = m;
    t.second = sec;
    return true;
}

}  // namespace

Conv to_int16(bool is_null, const std::string& bytes, int32_t& out) {
    return to_integer(is_null, bytes, -32768, 32767, out);
}

Conv to_int32(bool is_null, const std::string& bytes, int32_t& out) {
    return to_integer(is_null, bytes, std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max(), out);
}

Conv to_double(bool is_null, const std::string& bytes, double& out) {
    out = 0;
    if (is_null) return Conv::null_value;
    std::string s = trim(bytes);
    bool plain = false;
    if (!is_number_syntax(s, plain)) return Conv::invalid;
    double d = 0;
    if (!parse_double_c_locale(s, d) || !std::isfinite(d)) {
        // istringstream fails on out-of-range exponents; distinguish from
        // underflow, which is representable as 0.
        std::size_t e = s.find_first_of("eE");
        if (e != std::string::npos && s.find('-', e) == e + 1) {
            out = 0;
            return Conv::ok;
        }
        return Conv::overflow;
    }
    out = d;
    return Conv::ok;
}

Conv to_date(bool is_null, const std::string& bytes, DateParts& out) {
    out = DateParts{};
    if (is_null) return Conv::null_value;
    std::string s = trim(bytes);
    std::size_t i = 0;
    DateParts d;
    if (!read_fixed(s, i, 4, d.year)) return Conv::invalid;
    if (i >= s.size() || s[i] != '-') return Conv::invalid;
    ++i;
    if (!read_fixed(s, i, 2, d.month)) return Conv::invalid;
    if (i >= s.size() || s[i] != '-') return Conv::invalid;
    ++i;
    if (!read_fixed(s, i, 2, d.day)) return Conv::invalid;
    if (i < s.size()) {
        // DATETIME / TIMESTAMP: validate the time part too.
        if (s[i] != ' ' && s[i] != 'T') return Conv::invalid;
        TimeParts t;
        if (!parse_hms(s, i + 1, false, t) || t.hour > 23) return Conv::invalid;
    }
    if (d.month > 12 || d.day > 31) return Conv::invalid;
    out = d;
    return Conv::ok;
}

Conv to_time(bool is_null, const std::string& bytes, TimeParts& out) {
    out = TimeParts{};
    if (is_null) return Conv::null_value;
    std::string s = trim(bytes);
    TimeParts t;
    // DATETIME / TIMESTAMP: "YYYY-MM-DD HH:MM:SS[.f]"
    if (s.size() >= 19 && s[4] == '-' && s[7] == '-' && (s[10] == ' ' || s[10] == 'T')) {
        DateParts d;
        if (to_date(false, s, d) != Conv::ok) return Conv::invalid;
        if (!parse_hms(s, 11, false, t)) return Conv::invalid;
        out = t;
        return Conv::ok;
    }
    bool neg = !s.empty() && s[0] == '-';
    if (!parse_hms(s, neg ? 1 : 0, true, t)) return Conv::invalid;
    if (neg) {
        t.hour = -t.hour;
        t.minute = -t.minute;
        t.second = -t.second;
    }
    out = t;
    return Conv::ok;
}

}  // namespace fdm
