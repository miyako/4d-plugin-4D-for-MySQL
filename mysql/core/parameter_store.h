// Typed parameter registrations of one connection.
//
// Lifetime policy (the 2004 manual does not define one; see
// docs/compatibility-matrix.md):
//   * Registering a key that is already registered replaces its value.
//   * All registrations of a connection are consumed by the next
//     MySQL_Select or MySQL_Execute on that connection, whether it succeeds
//     or fails. Registrations therefore never accumulate.
//   * MySQL_Close discards pending registrations.
#ifndef FOURD_MYSQL_PARAMETER_STORE_H
#define FOURD_MYSQL_PARAMETER_STORE_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace fdm {

struct BoundValue {
    enum class Kind { int16, int32, real, text, date, bytes };
    Kind kind = Kind::int32;
    int32_t integer = 0;
    double real = 0;
    std::string bytes;  // UTF-8 text, or raw bytes for Picture/BLOB
    int32_t day = 0, month = 0, year = 0;

    static BoundValue make_int16(int32_t v);
    static BoundValue make_int32(int32_t v);
    static BoundValue make_real(double v);
    static BoundValue make_text(std::string utf8);
    static BoundValue make_date(int32_t day, int32_t month, int32_t year);
    static BoundValue make_bytes(std::string raw);
};

class ParameterStore {
public:
    void set(const std::string& key, BoundValue value);
    std::vector<std::string> keys() const;
    const BoundValue* find(const std::string& key) const;
    void clear();
    std::size_t size() const { return values_.size(); }

private:
    std::map<std::string, BoundValue> values_;
};

}  // namespace fdm

#endif
