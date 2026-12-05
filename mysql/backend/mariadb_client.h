// Thin RAII wrapper over MariaDB Connector/C.
//
// No Connector/C types appear in this header. Every result is fully stored
// on the client (mysql_store_result / mysql_stmt_store_result), so several
// selects can stay open on one connection while other statements run.
#ifndef FOURD_MYSQL_MARIADB_CLIENT_H
#define FOURD_MYSQL_MARIADB_CLIENT_H

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "../core/parameter_store.h"
#include "../core/server_address.h"

namespace fdm {

struct ServerError {
    int32_t code = 0;
    std::string message;  // UTF-8
};

struct FieldMeta {
    std::string name;  // UTF-8
    int type = 0;      // enum_field_types
    bool is_unsigned = false;
    bool is_binary = false;
};

struct Cell {
    bool is_null = true;
    std::string bytes;  // textual value, or raw bytes for binary columns
};

struct ConnectOptions {
    unsigned connect_timeout_seconds = 15;
    unsigned read_timeout_seconds = 300;
    unsigned write_timeout_seconds = 300;
    bool tls_preferred = true;  // false: never request TLS
};

class ResultSet {
public:
    virtual ~ResultSet() = default;
    virtual const std::vector<FieldMeta>& fields() const = 0;
    // Advances to the next row. Returns 1 for a row, 0 at the end, -1 on
    // error (err is set).
    virtual int next(ServerError& err) = 0;
    virtual const std::vector<Cell>& row() const = 0;
};

class Connection {
public:
    ~Connection();
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;

    static std::unique_ptr<Connection> open(const ServerAddress& address, const std::string& database,
                                            const std::string& user, const std::string& password,
                                            const ConnectOptions& options, ServerError& err);

    // Runs a statement. With no bound values the text protocol is used;
    // otherwise `sql` must contain one "?" per value and a server-side
    // prepared statement is used. Returns a result (with zero fields when the
    // statement produced no result set), or nullptr on error.
    std::unique_ptr<ResultSet> run(const std::string& sql, const std::vector<const BoundValue*>& values,
                                   ServerError& err);

    std::string server_version() const;
    std::string character_set() const;

    struct Impl;

private:
    explicit Connection(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

// Process-wide Connector/C setup and teardown.
void client_library_init();
void client_library_end();

}  // namespace fdm

#endif
