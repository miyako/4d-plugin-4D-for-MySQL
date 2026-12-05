#include "../../core/server_address.h"
#include "test.h"

using namespace fdm;

TEST_CASE("server address: host, host:port, defaults") {
    ServerAddress a;
    std::string err;
    CHECK(parse_server_address("db.example.com", a, err));
    CHECK_EQ(a.host, std::string("db.example.com")); CHECK_EQ(a.port, 3306u);
    CHECK(parse_server_address("mydomain:3308", a, err));
    CHECK_EQ(a.host, std::string("mydomain")); CHECK_EQ(a.port, 3308u);
    CHECK(parse_server_address("192.168.0.10:3307", a, err));
    CHECK_EQ(a.host, std::string("192.168.0.10")); CHECK_EQ(a.port, 3307u);
    CHECK(parse_server_address("  localhost  ", a, err));
    CHECK_EQ(a.host, std::string("localhost"));
    CHECK(parse_server_address("", a, err));
    CHECK_EQ(a.host, std::string("localhost"));
    CHECK(parse_server_address(":3310", a, err));
    CHECK_EQ(a.host, std::string("localhost")); CHECK_EQ(a.port, 3310u);
}

TEST_CASE("server address: IPv6") {
    ServerAddress a;
    std::string err;
    CHECK(parse_server_address("[::1]:3307", a, err));
    CHECK_EQ(a.host, std::string("::1")); CHECK_EQ(a.port, 3307u);
    CHECK(parse_server_address("[fe80::1]", a, err));
    CHECK_EQ(a.host, std::string("fe80::1")); CHECK_EQ(a.port, 3306u);
    CHECK(parse_server_address("fe80::1", a, err));
    CHECK_EQ(a.host, std::string("fe80::1")); CHECK_EQ(a.port, 3306u);
}

TEST_CASE("server address: malformed ports") {
    ServerAddress a;
    std::string err;
    CHECK(!parse_server_address("host:", a, err)); CHECK(!err.empty());
    CHECK(!parse_server_address("host:abc", a, err));
    CHECK(!parse_server_address("host:0", a, err));
    CHECK(!parse_server_address("host:65536", a, err));
    CHECK(!parse_server_address("host:123456", a, err));
    CHECK(!parse_server_address("[::1", a, err));
    CHECK(!parse_server_address("[::1]x", a, err));
    CHECK(parse_server_address("host:65535", a, err));
}
