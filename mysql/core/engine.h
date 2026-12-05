// Command semantics of the 28 original 4D for MySQL commands, independent
// of the 4D Plugin SDK. The 4D adapter (mysql-4dplugin.cpp) only converts
// parameters and return values; everything observable is decided here, so
// it can be tested natively against a live server.
//
// Identifiers: connection IDs and select IDs are drawn from one monotonic
// counter (1, 2, 3, ...), so an ID is never reused within a plugin session
// and a connection ID passed where a select ID is expected is rejected.
//
// Error state (per connection): every command that names a valid connection,
// or a select of a valid connection, first clears that connection's error
// and then records its own failure, if any. MySQL_ErrorCode and
// MySQL_ErrorString read the state without changing it. A failure on one
// connection never changes another connection's state.
#ifndef FOURD_MYSQL_ENGINE_H
#define FOURD_MYSQL_ENGINE_H

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>

#include "../backend/mariadb_client.h"
#include "../compatibility/picture_codec.h"
#include "../compatibility/value_conversion.h"
#include "errors.h"
#include "parameter_store.h"

namespace fdm {

class Engine {
public:
    static Engine& instance();

    // --- connection lifecycle ---------------------------------------------
    // `context` scopes MySQL_LastConnectFailure (the adapter passes the 4D
    // process number, so concurrent processes do not see each other's text).
    int32_t connect(int32_t context, const std::string& server, const std::string& database,
                    const std::string& user, const std::string& password);
    std::string last_connect_failure(int32_t context);
    void forget_context(int32_t context);
    void close(int32_t conn_id);

    // --- parameters -------------------------------------------------------
    void add_parameter(int32_t conn_id, const std::string& key, BoundValue value);

    // --- execution --------------------------------------------------------
    int32_t select(int32_t conn_id, const std::string& sql);
    void execute(int32_t conn_id, const std::string& sql);

    // --- errors and metadata ----------------------------------------------
    int32_t error_code(int32_t conn_id);
    std::string error_string(int32_t conn_id);
    int32_t field_count(int32_t select_id);
    std::string field_name(int32_t select_id, int32_t field_index);

    // --- rows ---------------------------------------------------------------
    int32_t next_row(int32_t select_id);
    std::string get_text(int32_t select_id, int32_t field_index);
    int32_t get_integer(int32_t select_id, int32_t field_index);
    int32_t get_longint(int32_t select_id, int32_t field_index);
    double get_real(int32_t select_id, int32_t field_index);
    DateParts get_date(int32_t select_id, int32_t field_index);
    TimeParts get_time(int32_t select_id, int32_t field_index);
    std::string get_blob(int32_t select_id, int32_t field_index);
    // Returns true with validated image bytes; false (error recorded) for
    // NULL, empty, malformed or unsupported data.
    bool get_picture(int32_t select_id, int32_t field_index, std::string& bytes, ImageFormat& format);
    void close_select(int32_t select_id);

    // --- adapter support --------------------------------------------------
    // Records an error raised in the adapter (e.g. picture extraction).
    void set_error(int32_t conn_id, int32_t code, const std::string& message);
    // Same, for the connection that owns a select.
    void set_select_error(int32_t select_id, int32_t code, const std::string& message);
    // Records a connection failure without attempting to connect.
    void set_connect_failure(int32_t context, const std::string& message);
    bool is_connection(int32_t conn_id);
    void shutdown();

    // Connection/session settings used by new connections (tests only).
    void set_connect_options(const ConnectOptions& options);

    // Introspection for tests.
    std::size_t connection_count();
    std::size_t select_count();
    std::size_t pending_parameter_count(int32_t conn_id);

private:
    Engine() = default;

    struct ConnectionState {
        std::unique_ptr<Connection> db;
        ParameterStore params;
        int32_t error_code = 0;
        std::string error_message;
    };
    struct SelectState {
        int32_t conn_id = 0;
        std::unique_ptr<ResultSet> result;
        bool has_row = false;
        bool exhausted = false;
    };

    int32_t allocate_id();
    ConnectionState* find_connection(int32_t conn_id);
    // Looks up a select, clears its connection's error, and validates
    // field_index / current row when requested. Returns nullptr after
    // recording the failure.
    SelectState* begin_select_op(int32_t select_id);
    const Cell* current_cell(int32_t select_id, int32_t field_index, ConnectionState*& conn);
    std::unique_ptr<ResultSet> run(ConnectionState& conn, const std::string& sql);
    static void record(ConnectionState& conn, int32_t code, std::string message);
    static void record_conversion(ConnectionState& conn, Conv result, const char* target);

    std::mutex mutex_;
    int32_t next_id_ = 1;
    std::map<int32_t, ConnectionState> connections_;
    std::map<int32_t, SelectState> selects_;
    std::map<int32_t, std::string> connect_failures_;
    ConnectOptions connect_options_;
};

}  // namespace fdm

#endif
