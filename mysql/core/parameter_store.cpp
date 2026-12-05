#include "parameter_store.h"

#include <utility>

namespace fdm {

BoundValue BoundValue::make_int16(int32_t v) {
    BoundValue b;
    b.kind = Kind::int16;
    b.integer = v;
    return b;
}

BoundValue BoundValue::make_int32(int32_t v) {
    BoundValue b;
    b.kind = Kind::int32;
    b.integer = v;
    return b;
}

BoundValue BoundValue::make_real(double v) {
    BoundValue b;
    b.kind = Kind::real;
    b.real = v;
    return b;
}

BoundValue BoundValue::make_text(std::string utf8) {
    BoundValue b;
    b.kind = Kind::text;
    b.bytes = std::move(utf8);
    return b;
}

BoundValue BoundValue::make_date(int32_t day, int32_t month, int32_t year) {
    BoundValue b;
    b.kind = Kind::date;
    b.day = day;
    b.month = month;
    b.year = year;
    return b;
}

BoundValue BoundValue::make_bytes(std::string raw) {
    BoundValue b;
    b.kind = Kind::bytes;
    b.bytes = std::move(raw);
    return b;
}

void ParameterStore::set(const std::string& key, BoundValue value) { values_[key] = std::move(value); }

std::vector<std::string> ParameterStore::keys() const {
    std::vector<std::string> out;
    out.reserve(values_.size());
    for (const auto& kv : values_) out.push_back(kv.first);
    return out;
}

const BoundValue* ParameterStore::find(const std::string& key) const {
    auto it = values_.find(key);
    return it == values_.end() ? nullptr : &it->second;
}

void ParameterStore::clear() { values_.clear(); }

}  // namespace fdm
