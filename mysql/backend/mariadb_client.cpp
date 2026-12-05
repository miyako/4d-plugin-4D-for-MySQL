#include "mariadb_client.h"

#include <mysql.h>
#include <errmsg.h>

#include <cstring>
#include <mutex>

namespace fdm {

namespace {

// Values larger than this are streamed with mysql_stmt_send_long_data so a
// single packet never has to hold them.
constexpr std::size_t kLongDataThreshold = 1u << 20;
constexpr std::size_t kLongDataChunk = 1u << 20;
constexpr std::size_t kInitialCellCapacity = 256;

void set_error(ServerError& err, MYSQL* mysql) {
    err.code = static_cast<int32_t>(mysql_errno(mysql));
    const char* msg = mysql_error(mysql);
    err.message = msg ? msg : "";
    if (err.code == 0) {
        err.code = CR_UNKNOWN_ERROR;
        if (err.message.empty()) err.message = "Unknown MySQL client error";
    }
}

void set_error(ServerError& err, MYSQL_STMT* stmt) {
    err.code = static_cast<int32_t>(mysql_stmt_errno(stmt));
    const char* msg = mysql_stmt_error(stmt);
    err.message = msg ? msg : "";
    if (err.code == 0) {
        err.code = CR_UNKNOWN_ERROR;
        if (err.message.empty()) err.message = "Unknown MySQL statement error";
    }
}

FieldMeta meta_from(const MYSQL_FIELD& f) {
    FieldMeta m;
    m.name.assign(f.name ? f.name : "", f.name ? f.name_length : 0);
    m.type = static_cast<int>(f.type);
    m.is_unsigned = (f.flags & UNSIGNED_FLAG) != 0;
    m.is_binary = f.charsetnr == 63;
    return m;
}

// A statement that produced no result set (INSERT, UPDATE, DDL, ...).
class EmptyResult final : public ResultSet {
public:
    const std::vector<FieldMeta>& fields() const override { return fields_; }
    int next(ServerError&) override { return 0; }
    const std::vector<Cell>& row() const override { return row_; }

private:
    std::vector<FieldMeta> fields_;
    std::vector<Cell> row_;
};

// Text-protocol result stored with mysql_store_result.
class TextResult final : public ResultSet {
public:
    explicit TextResult(MYSQL_RES* res) : res_(res) {
        unsigned n = mysql_num_fields(res_);
        MYSQL_FIELD* f = mysql_fetch_fields(res_);
        fields_.reserve(n);
        for (unsigned i = 0; i < n; ++i) fields_.push_back(meta_from(f[i]));
        row_.resize(n);
    }
    ~TextResult() override { mysql_free_result(res_); }

    const std::vector<FieldMeta>& fields() const override { return fields_; }

    int next(ServerError&) override {
        // Stored results cannot fail while fetching.
        MYSQL_ROW r = mysql_fetch_row(res_);
        if (!r) {
            for (auto& c : row_) c = Cell{};
            return 0;
        }
        unsigned long* lengths = mysql_fetch_lengths(res_);
        for (std::size_t i = 0; i < row_.size(); ++i) {
            if (r[i]) {
                row_[i].is_null = false;
                row_[i].bytes.assign(r[i], lengths[i]);
            } else {
                row_[i].is_null = true;
                row_[i].bytes.clear();
            }
        }
        return 1;
    }

    const std::vector<Cell>& row() const override { return row_; }

private:
    MYSQL_RES* res_;
    std::vector<FieldMeta> fields_;
    std::vector<Cell> row_;
};

// Binary-protocol result stored with mysql_stmt_store_result. Every column
// is fetched into a string buffer, so Connector/C renders numbers and
// temporal values in MySQL's textual format and binary columns as raw bytes.
class StatementResult final : public ResultSet {
public:
    StatementResult(MYSQL_STMT* stmt, MYSQL_RES* meta) : stmt_(stmt), meta_(meta) {
        unsigned n = mysql_num_fields(meta_);
        MYSQL_FIELD* f = mysql_fetch_fields(meta_);
        fields_.reserve(n);
        for (unsigned i = 0; i < n; ++i) fields_.push_back(meta_from(f[i]));
        row_.resize(n);
        buffers_.resize(n);
        lengths_.resize(n);
        nulls_.resize(n);
        errors_.resize(n);
        binds_.resize(n);
        for (unsigned i = 0; i < n; ++i) buffers_[i].resize(kInitialCellCapacity);
    }
    ~StatementResult() override {
        mysql_free_result(meta_);
        mysql_stmt_close(stmt_);
    }

    bool bind(ServerError& err) {
        for (std::size_t i = 0; i < binds_.size(); ++i) {
            std::memset(&binds_[i], 0, sizeof(MYSQL_BIND));
            binds_[i].buffer_type = MYSQL_TYPE_STRING;
            binds_[i].buffer = buffers_[i].data();
            binds_[i].buffer_length = static_cast<unsigned long>(buffers_[i].size());
            binds_[i].length = &lengths_[i];
            binds_[i].is_null = &nulls_[i];
            binds_[i].error = &errors_[i];
        }
        if (!binds_.empty() && mysql_stmt_bind_result(stmt_, binds_.data())) {
            set_error(err, stmt_);
            return false;
        }
        return true;
    }

    const std::vector<FieldMeta>& fields() const override { return fields_; }

    int next(ServerError& err) override {
        int rc = mysql_stmt_fetch(stmt_);
        if (rc == MYSQL_NO_DATA) {
            for (auto& c : row_) c = Cell{};
            return 0;
        }
        if (rc == 1) {
            set_error(err, stmt_);
            return -1;
        }
        bool rebind = false;
        for (std::size_t i = 0; i < row_.size(); ++i) {
            if (nulls_[i]) {
                row_[i].is_null = true;
                row_[i].bytes.clear();
                continue;
            }
            std::size_t len = lengths_[i];
            if (len > buffers_[i].size()) {
                // Truncated: fetch the whole column into a larger buffer.
                buffers_[i].resize(len);
                MYSQL_BIND b;
                std::memset(&b, 0, sizeof b);
                unsigned long got = 0;
                b.buffer_type = MYSQL_TYPE_STRING;
                b.buffer = buffers_[i].data();
                b.buffer_length = static_cast<unsigned long>(len);
                b.length = &got;
                if (mysql_stmt_fetch_column(stmt_, &b, static_cast<unsigned>(i), 0)) {
                    set_error(err, stmt_);
                    return -1;
                }
                rebind = true;
            }
            row_[i].is_null = false;
            row_[i].bytes.assign(buffers_[i].data(), len);
        }
        if (rebind && !bind(err)) return -1;
        return 1;
    }

    const std::vector<Cell>& row() const override { return row_; }

private:
    MYSQL_STMT* stmt_;
    MYSQL_RES* meta_;
    std::vector<FieldMeta> fields_;
    std::vector<Cell> row_;
    std::vector<std::vector<char>> buffers_;
    std::vector<unsigned long> lengths_;
    std::vector<my_bool> nulls_;
    std::vector<my_bool> errors_;
    std::vector<MYSQL_BIND> binds_;
};

struct StmtGuard {
    MYSQL_STMT* stmt;
    ~StmtGuard() {
        if (stmt) mysql_stmt_close(stmt);
    }
    MYSQL_STMT* release() {
        MYSQL_STMT* s = stmt;
        stmt = nullptr;
        return s;
    }
};

// Drains any further result sets (e.g. from CALL) so the connection stays usable.
void drain_more_results(MYSQL* mysql) {
    while (mysql_more_results(mysql)) {
        if (mysql_next_result(mysql) != 0) break;
        MYSQL_RES* extra = mysql_store_result(mysql);
        if (extra) mysql_free_result(extra);
    }
}

}  // namespace

struct Connection::Impl {
    MYSQL* mysql = nullptr;
    ~Impl() {
        if (mysql) mysql_close(mysql);
    }
};

Connection::Connection(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
Connection::~Connection() = default;

std::unique_ptr<Connection> Connection::open(const ServerAddress& address, const std::string& database,
                                             const std::string& user, const std::string& password,
                                             const ConnectOptions& options, ServerError& err) {
    client_library_init();
    auto impl = std::make_unique<Impl>();
    impl->mysql = mysql_init(nullptr);
    if (!impl->mysql) {
        err.code = CR_OUT_OF_MEMORY;
        err.message = "MySQL client could not allocate a connection handle";
        return nullptr;
    }
    MYSQL* m = impl->mysql;
    unsigned int protocol = MYSQL_PROTOCOL_TCP;
    unsigned int connect_timeout = options.connect_timeout_seconds;
    unsigned int read_timeout = options.read_timeout_seconds;
    unsigned int write_timeout = options.write_timeout_seconds;
    unsigned int local_infile = 0;
    mysql_options(m, MYSQL_SET_CHARSET_NAME, "utf8mb4");
    mysql_options(m, MYSQL_OPT_PROTOCOL, &protocol);
    mysql_options(m, MYSQL_OPT_CONNECT_TIMEOUT, &connect_timeout);
    mysql_options(m, MYSQL_OPT_READ_TIMEOUT, &read_timeout);
    mysql_options(m, MYSQL_OPT_WRITE_TIMEOUT, &write_timeout);
    mysql_options(m, MYSQL_OPT_LOCAL_INFILE, &local_infile);
    // TLS policy "preferred" (see docs/compatibility-matrix.md): encrypt when
    // the server offers TLS, fall back to plaintext when it does not, and do
    // not verify the server certificate. Connector/C 3.4 otherwise requires
    // TLS with a verified certificate, which the 2004 API has no way to
    // configure and which would refuse servers the original plugin reached.
    my_bool tls_enforce = options.tls_preferred ? 1 : 0;
    my_bool tls_verify = 0;
    mysql_options(m, MYSQL_OPT_SSL_ENFORCE, &tls_enforce);
    mysql_options(m, MYSQL_OPT_SSL_VERIFY_SERVER_CERT, &tls_verify);

    if (!mysql_real_connect(m, address.host.c_str(), user.c_str(), password.c_str(),
                            database.empty() ? nullptr : database.c_str(), address.port, nullptr, 0)) {
        set_error(err, m);
        return nullptr;
    }
    return std::unique_ptr<Connection>(new Connection(std::move(impl)));
}

std::unique_ptr<ResultSet> Connection::run(const std::string& sql, const std::vector<const BoundValue*>& values,
                                           ServerError& err) {
    MYSQL* m = impl_->mysql;

    if (values.empty()) {
        if (mysql_real_query(m, sql.data(), static_cast<unsigned long>(sql.size())) != 0) {
            set_error(err, m);
            return nullptr;
        }
        MYSQL_RES* res = mysql_store_result(m);
        if (!res) {
            if (mysql_field_count(m) != 0) {
                set_error(err, m);
                return nullptr;
            }
            drain_more_results(m);
            return std::make_unique<EmptyResult>();
        }
        auto result = std::make_unique<TextResult>(res);
        drain_more_results(m);
        return result;
    }

    StmtGuard guard{mysql_stmt_init(m)};
    MYSQL_STMT* stmt = guard.stmt;
    if (!stmt) {
        set_error(err, m);
        return nullptr;
    }
    if (mysql_stmt_prepare(stmt, sql.data(), static_cast<unsigned long>(sql.size())) != 0) {
        set_error(err, stmt);
        return nullptr;
    }
    if (mysql_stmt_param_count(stmt) != values.size()) {
        err.code = CR_PARAMS_NOT_BOUND;
        err.message = "Parameter marker count does not match the registered parameters";
        return nullptr;
    }

    const std::size_t n = values.size();
    std::vector<MYSQL_BIND> binds(n);
    std::vector<short> shorts(n);
    std::vector<int> ints(n);
    std::vector<double> doubles(n);
    std::vector<MYSQL_TIME> times(n);
    std::vector<unsigned long> lengths(n);
    std::vector<bool> long_data(n, false);
    static char empty_buffer[1] = {0};

    for (std::size_t i = 0; i < n; ++i) {
        const BoundValue& v = *values[i];
        MYSQL_BIND& b = binds[i];
        std::memset(&b, 0, sizeof b);
        switch (v.kind) {
            case BoundValue::Kind::int16:
                shorts[i] = static_cast<short>(v.integer);
                b.buffer_type = MYSQL_TYPE_SHORT;
                b.buffer = &shorts[i];
                break;
            case BoundValue::Kind::int32:
                ints[i] = v.integer;
                b.buffer_type = MYSQL_TYPE_LONG;
                b.buffer = &ints[i];
                break;
            case BoundValue::Kind::real:
                doubles[i] = v.real;
                b.buffer_type = MYSQL_TYPE_DOUBLE;
                b.buffer = &doubles[i];
                break;
            case BoundValue::Kind::date:
                std::memset(&times[i], 0, sizeof(MYSQL_TIME));
                times[i].year = static_cast<unsigned>(v.year);
                times[i].month = static_cast<unsigned>(v.month);
                times[i].day = static_cast<unsigned>(v.day);
                times[i].time_type = MYSQL_TIMESTAMP_DATE;
                b.buffer_type = MYSQL_TYPE_DATE;
                b.buffer = &times[i];
                break;
            case BoundValue::Kind::text:
            case BoundValue::Kind::bytes:
                b.buffer_type = v.kind == BoundValue::Kind::text ? MYSQL_TYPE_STRING : MYSQL_TYPE_BLOB;
                if (v.bytes.size() > kLongDataThreshold) {
                    long_data[i] = true;
                    b.buffer = nullptr;
                    b.buffer_length = 0;
                } else {
                    lengths[i] = static_cast<unsigned long>(v.bytes.size());
                    b.buffer = v.bytes.empty() ? empty_buffer : const_cast<char*>(v.bytes.data());
                    b.buffer_length = lengths[i];
                    b.length = &lengths[i];
                }
                break;
        }
    }

    if (mysql_stmt_bind_param(stmt, binds.data())) {
        set_error(err, stmt);
        return nullptr;
    }
    for (std::size_t i = 0; i < n; ++i) {
        if (!long_data[i]) continue;
        const std::string& data = values[i]->bytes;
        for (std::size_t off = 0; off < data.size(); off += kLongDataChunk) {
            std::size_t chunk = data.size() - off < kLongDataChunk ? data.size() - off : kLongDataChunk;
            if (mysql_stmt_send_long_data(stmt, static_cast<unsigned>(i), data.data() + off,
                                          static_cast<unsigned long>(chunk))) {
                set_error(err, stmt);
                return nullptr;
            }
        }
    }
    if (mysql_stmt_execute(stmt) != 0) {
        set_error(err, stmt);
        return nullptr;
    }

    MYSQL_RES* meta = mysql_stmt_result_metadata(stmt);
    if (!meta) {
        if (mysql_stmt_field_count(stmt) != 0) {
            set_error(err, stmt);
            return nullptr;
        }
        return std::make_unique<EmptyResult>();
    }
    if (mysql_stmt_store_result(stmt) != 0) {
        set_error(err, stmt);
        mysql_free_result(meta);
        return nullptr;
    }
    auto result = std::make_unique<StatementResult>(guard.release(), meta);
    if (!result->bind(err)) return nullptr;
    return result;
}

std::string Connection::server_version() const {
    const char* v = mysql_get_server_info(impl_->mysql);
    return v ? v : "";
}

std::string Connection::character_set() const {
    const char* v = mysql_character_set_name(impl_->mysql);
    return v ? v : "";
}

namespace {
std::once_flag g_init_once;
bool g_initialized = false;
}  // namespace

void client_library_init() {
    std::call_once(g_init_once, [] {
        mysql_library_init(0, nullptr, nullptr);
        g_initialized = true;
    });
}

void client_library_end() {
    if (g_initialized) {
        mysql_library_end();
        g_initialized = false;
    }
}

}  // namespace fdm
