#include "server_address.h"

namespace fdm {

namespace {

std::string trim(const std::string& s) {
    std::size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' || s[e - 1] == '\n')) --e;
    return s.substr(b, e - b);
}

bool parse_port(const std::string& s, unsigned& port, std::string& error) {
    if (s.empty() || s.size() > 5) {
        error = "Invalid port in server address: \"" + s + "\"";
        return false;
    }
    unsigned v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') {
            error = "Invalid port in server address: \"" + s + "\"";
            return false;
        }
        v = v * 10 + static_cast<unsigned>(c - '0');
    }
    if (v == 0 || v > 65535) {
        error = "Port out of range in server address: \"" + s + "\"";
        return false;
    }
    port = v;
    return true;
}

}  // namespace

bool parse_server_address(const std::string& server, ServerAddress& out, std::string& error) {
    out = ServerAddress{};
    error.clear();
    std::string s = trim(server);

    if (!s.empty() && s.front() == '[') {
        std::size_t close = s.find(']');
        if (close == std::string::npos || close == 1) {
            error = "Malformed IPv6 server address: \"" + s + "\"";
            return false;
        }
        out.host = s.substr(1, close - 1);
        std::string rest = s.substr(close + 1);
        if (rest.empty()) return true;
        if (rest.front() != ':') {
            error = "Malformed IPv6 server address: \"" + s + "\"";
            return false;
        }
        return parse_port(rest.substr(1), out.port, error);
    }

    std::size_t first = s.find(':');
    std::size_t last = s.rfind(':');
    if (first != std::string::npos && first == last) {
        out.host = trim(s.substr(0, first));
        if (!parse_port(trim(s.substr(first + 1)), out.port, error)) return false;
    } else {
        out.host = s;  // plain host, or bare IPv6 literal with several colons
    }
    if (out.host.empty()) out.host = "localhost";
    return true;
}

}  // namespace fdm
