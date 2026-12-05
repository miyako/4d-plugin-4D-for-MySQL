#include "engine.h"

#include <limits>
#include <vector>

#include "../compatibility/placeholder_lexer.h"
#include "server_address.h"

namespace fdm {

Engine& Engine::instance() {
    static Engine engine;
    return engine;
}

int32_t Engine::allocate_id() {
    if (next_id_ == std::numeric_limits<int32_t>::max()) return 0;  // exhausted: refuse rather than reuse
    return next_id_++;
}

Engine::ConnectionState* Engine::find_connection(int32_t conn_id) {
    auto it = connections_.find(conn_id);
    return it == connections_.end() ? nullptr : &it->second;
}

void Engine::record(ConnectionState& conn, int32_t code, std::string message) {
    conn.error_code = code;
    conn.error_message = std::move(message);
}

void Engine::record_conversion(ConnectionState& conn, Conv result, const char* target) {
    switch (result) {
        case Conv::ok: break;
        case Conv::null_value:
            record(conn, kErrNullValue, "Field value is NULL");
            break;
        case Conv::invalid:
            record(conn, std::string(target) == "date" || std::string(target) == "time" ? kErrInvalidDateTime
                                                                                          : kErrConversion,
                   std::string("Field value cannot be converted to ") + target);
            break;
        case Conv::overflow:
            record(conn, kErrOverflow, std::string("Field value is out of range for ") + target);
            break;
    }
}

// --- connection lifecycle -------------------------------------------------

int32_t Engine::connect(int32_t context, const std::string& server, const std::string& database,
                        const std::string& user, const std::string& password) {
    std::lock_guard<std::mutex> lock(mutex_);
    ServerAddress address;
    std::string parse_error;
    if (!parse_server_address(server, address, parse_error)) {
        connect_failures_[context] = parse_error;
        return 0;
    }
    ServerError err;
    auto db = Connection::open(address, database, user, password, connect_options_, err);
    if (!db) {
        connect_failures_[context] = err.message.empty() ? "Connection failed" : err.message;
        return 0;
    }
    int32_t id = allocate_id();
    if (id == 0) {
        connect_failures_[context] = "No more connection identifiers are available";
        return 0;
    }
    connect_failures_.erase(context);
    connections_[id].db = std::move(db);
    return id;
}

std::string Engine::last_connect_failure(int32_t context) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = connect_failures_.find(context);
    return it == connect_failures_.end() ? std::string() : it->second;
}

void Engine::forget_context(int32_t context) {
    std::lock_guard<std::mutex> lock(mutex_);
    connect_failures_.erase(context);
}

void Engine::close(int32_t conn_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = connections_.find(conn_id);
    if (it == connections_.end()) return;  // repeated/invalid close is a no-op
    // Release every select of this connection before the connection itself.
    for (auto s = selects_.begin(); s != selects_.end();) {
        if (s->second.conn_id == conn_id)
            s = selects_.erase(s);
        else
            ++s;
    }
    connections_.erase(it);
}

// --- parameters -------------------------------------------------------------

void Engine::add_parameter(int32_t conn_id, const std::string& key, BoundValue value) {
    std::lock_guard<std::mutex> lock(mutex_);
    ConnectionState* conn = find_connection(conn_id);
    if (!conn) return;
    record(*conn, kNoError, "");
    if (key.empty()) {
        record(*conn, kErrInvalidKey, "Parameter key must not be empty");
        return;
    }
    if (value.kind == BoundValue::Kind::int16 && (value.integer < -32768 || value.integer > 32767)) {
        record(*conn, kErrParameterRange, "Integer parameter is outside -32768..32767");
        return;
    }
    conn->params.set(key, std::move(value));
}

// --- execution --------------------------------------------------------------

std::unique_ptr<ResultSet> Engine::run(ConnectionState& conn, const std::string& sql) {
    record(conn, kNoError, "");
    std::vector<const BoundValue*> values;
    std::string statement = sql;
    if (conn.params.size() > 0) {
        LexResult lex = rewrite_placeholders(sql, conn.params.keys());
        statement = lex.sql;
        values.reserve(lex.keys.size());
        for (const auto& k : lex.keys) values.push_back(conn.params.find(k));
    }
    ServerError err;
    std::unique_ptr<ResultSet> result = conn.db->run(statement, values, err);
    conn.params.clear();  // registrations are consumed by every Select/Execute
    if (!result) record(conn, err.code, err.message);
    return result;
}

int32_t Engine::select(int32_t conn_id, const std::string& sql) {
    std::lock_guard<std::mutex> lock(mutex_);
    ConnectionState* conn = find_connection(conn_id);
    if (!conn) return 0;
    std::unique_ptr<ResultSet> result = run(*conn, sql);
    if (!result) return 0;
    int32_t id = allocate_id();
    if (id == 0) {
        record(*conn, kErrInternal, "No more select identifiers are available");
        return 0;
    }
    SelectState& s = selects_[id];
    s.conn_id = conn_id;
    s.result = std::move(result);
    return id;
}

void Engine::execute(int32_t conn_id, const std::string& sql) {
    std::lock_guard<std::mutex> lock(mutex_);
    ConnectionState* conn = find_connection(conn_id);
    if (!conn) return;
    run(*conn, sql);  // any result set is discarded
}

// --- errors and metadata ----------------------------------------------------

int32_t Engine::error_code(int32_t conn_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    ConnectionState* conn = find_connection(conn_id);
    return conn ? conn->error_code : kErrInvalidConnection;
}

std::string Engine::error_string(int32_t conn_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    ConnectionState* conn = find_connection(conn_id);
    return conn ? conn->error_message : std::string("Invalid connection ID");
}

Engine::SelectState* Engine::begin_select_op(int32_t select_id) {
    auto it = selects_.find(select_id);
    if (it == selects_.end()) return nullptr;
    ConnectionState* conn = find_connection(it->second.conn_id);
    if (!conn) return nullptr;  // cannot happen: closing a connection removes its selects
    record(*conn, kNoError, "");
    return &it->second;
}

int32_t Engine::field_count(int32_t select_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    SelectState* s = begin_select_op(select_id);
    return s ? static_cast<int32_t>(s->result->fields().size()) : 0;
}

std::string Engine::field_name(int32_t select_id, int32_t field_index) {
    std::lock_guard<std::mutex> lock(mutex_);
    SelectState* s = begin_select_op(select_id);
    if (!s) return {};
    const auto& fields = s->result->fields();
    if (field_index < 0 || static_cast<std::size_t>(field_index) >= fields.size()) {
        record(*find_connection(s->conn_id), kErrFieldIndex, "Field index out of range");
        return {};
    }
    return fields[static_cast<std::size_t>(field_index)].name;
}

// --- rows -----------------------------------------------------------------

int32_t Engine::next_row(int32_t select_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    SelectState* s = begin_select_op(select_id);
    if (!s) return 0;
    if (s->exhausted) return 0;
    ServerError err;
    int rc = s->result->next(err);
    if (rc == 1) {
        s->has_row = true;
        return 1;
    }
    s->has_row = false;
    s->exhausted = true;
    if (rc < 0) record(*find_connection(s->conn_id), err.code, err.message);
    return 0;
}

const Cell* Engine::current_cell(int32_t select_id, int32_t field_index, ConnectionState*& conn) {
    conn = nullptr;
    SelectState* s = begin_select_op(select_id);
    if (!s) return nullptr;
    conn = find_connection(s->conn_id);
    const auto& row = s->result->row();
    if (field_index < 0 || static_cast<std::size_t>(field_index) >= s->result->fields().size()) {
        record(*conn, kErrFieldIndex, "Field index out of range");
        return nullptr;
    }
    if (!s->has_row) {
        record(*conn, kErrNoCurrentRow, "No current row: call MySQL_NextRow first");
        return nullptr;
    }
    return &row[static_cast<std::size_t>(field_index)];
}

std::string Engine::get_text(int32_t select_id, int32_t field_index) {
    std::lock_guard<std::mutex> lock(mutex_);
    ConnectionState* conn;
    const Cell* cell = current_cell(select_id, field_index, conn);
    if (!cell) return {};
    if (cell->is_null) {
        record(*conn, kErrNullValue, "Field value is NULL");
        return {};
    }
    return cell->bytes;
}

int32_t Engine::get_integer(int32_t select_id, int32_t field_index) {
    std::lock_guard<std::mutex> lock(mutex_);
    ConnectionState* conn;
    const Cell* cell = current_cell(select_id, field_index, conn);
    if (!cell) return 0;
    int32_t v = 0;
    record_conversion(*conn, to_int16(cell->is_null, cell->bytes, v), "Integer");
    return v;
}

int32_t Engine::get_longint(int32_t select_id, int32_t field_index) {
    std::lock_guard<std::mutex> lock(mutex_);
    ConnectionState* conn;
    const Cell* cell = current_cell(select_id, field_index, conn);
    if (!cell) return 0;
    int32_t v = 0;
    record_conversion(*conn, to_int32(cell->is_null, cell->bytes, v), "Longint");
    return v;
}

double Engine::get_real(int32_t select_id, int32_t field_index) {
    std::lock_guard<std::mutex> lock(mutex_);
    ConnectionState* conn;
    const Cell* cell = current_cell(select_id, field_index, conn);
    if (!cell) return 0;
    double v = 0;
    record_conversion(*conn, to_double(cell->is_null, cell->bytes, v), "Real");
    return v;
}

DateParts Engine::get_date(int32_t select_id, int32_t field_index) {
    std::lock_guard<std::mutex> lock(mutex_);
    ConnectionState* conn;
    const Cell* cell = current_cell(select_id, field_index, conn);
    DateParts d;
    if (!cell) return d;
    record_conversion(*conn, to_date(cell->is_null, cell->bytes, d), "date");
    return d;
}

TimeParts Engine::get_time(int32_t select_id, int32_t field_index) {
    std::lock_guard<std::mutex> lock(mutex_);
    ConnectionState* conn;
    const Cell* cell = current_cell(select_id, field_index, conn);
    TimeParts t;
    if (!cell) return t;
    record_conversion(*conn, to_time(cell->is_null, cell->bytes, t), "time");
    return t;
}

std::string Engine::get_blob(int32_t select_id, int32_t field_index) {
    std::lock_guard<std::mutex> lock(mutex_);
    ConnectionState* conn;
    const Cell* cell = current_cell(select_id, field_index, conn);
    if (!cell) return {};
    if (cell->is_null) {
        record(*conn, kErrNullValue, "Field value is NULL");
        return {};
    }
    return cell->bytes;
}

bool Engine::get_picture(int32_t select_id, int32_t field_index, std::string& bytes, ImageFormat& format) {
    std::lock_guard<std::mutex> lock(mutex_);
    bytes.clear();
    format = ImageFormat::none;
    ConnectionState* conn;
    const Cell* cell = current_cell(select_id, field_index, conn);
    if (!cell) return false;
    if (cell->is_null) {
        record(*conn, kErrNullValue, "Field value is NULL");
        return false;
    }
    std::string reason;
    ImageFormat f = validate_image(reinterpret_cast<const unsigned char*>(cell->bytes.data()), cell->bytes.size(),
                                   reason);
    if (f == ImageFormat::none) {
        record(*conn, kErrPictureFormat, reason);
        return false;
    }
    bytes = cell->bytes;
    format = f;
    return true;
}

void Engine::close_select(int32_t select_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = selects_.find(select_id);
    if (it == selects_.end()) return;  // repeated/invalid close is a no-op
    if (ConnectionState* conn = find_connection(it->second.conn_id)) record(*conn, kNoError, "");
    selects_.erase(it);
}

// --- adapter support ------------------------------------------------------

void Engine::set_error(int32_t conn_id, int32_t code, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (ConnectionState* conn = find_connection(conn_id)) record(*conn, code, message);
}

void Engine::set_select_error(int32_t select_id, int32_t code, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = selects_.find(select_id);
    if (it == selects_.end()) return;
    if (ConnectionState* conn = find_connection(it->second.conn_id)) record(*conn, code, message);
}

void Engine::set_connect_failure(int32_t context, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    connect_failures_[context] = message;
}

bool Engine::is_connection(int32_t conn_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    return find_connection(conn_id) != nullptr;
}

void Engine::shutdown() {
    std::lock_guard<std::mutex> lock(mutex_);
    selects_.clear();
    connections_.clear();
    connect_failures_.clear();
}

void Engine::set_connect_options(const ConnectOptions& options) {
    std::lock_guard<std::mutex> lock(mutex_);
    connect_options_ = options;
}

std::size_t Engine::connection_count() {
    std::lock_guard<std::mutex> lock(mutex_);
    return connections_.size();
}

std::size_t Engine::select_count() {
    std::lock_guard<std::mutex> lock(mutex_);
    return selects_.size();
}

std::size_t Engine::pending_parameter_count(int32_t conn_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    ConnectionState* conn = find_connection(conn_id);
    return conn ? conn->params.size() : 0;
}

}  // namespace fdm
