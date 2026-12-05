// Parsing of the MySQL_Connect "server" argument.
//
// The 2004 manual allows a DNS name or IPv4 address with an optional port
// suffix ("mydomain:3308"). Accepted forms:
//
//   host                 -> host, default port 3306
//   host:port            -> host, port (1..65535)
//   [ipv6]               -> ipv6, default port
//   [ipv6]:port          -> ipv6, port
//   ipv6 (2+ colons)     -> treated as a bare IPv6 literal, default port
//
// Surrounding whitespace is ignored. An empty host means "localhost".
// The connection always uses TCP, so "localhost" is never redirected to a
// Unix socket or named pipe.
#ifndef FOURD_MYSQL_SERVER_ADDRESS_H
#define FOURD_MYSQL_SERVER_ADDRESS_H

#include <string>

namespace fdm {

constexpr unsigned kDefaultMySQLPort = 3306;

struct ServerAddress {
    std::string host;
    unsigned port = kDefaultMySQLPort;
};

// Returns false and sets `error` for an empty or malformed port.
bool parse_server_address(const std::string& server, ServerAddress& out, std::string& error);

}  // namespace fdm

#endif
