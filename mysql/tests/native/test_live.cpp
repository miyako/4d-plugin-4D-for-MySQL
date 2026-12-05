// Live tests of the engine against a real MySQL/MariaDB server.
// They run only when FDM_TEST_SERVER is set (see test_main.cpp).
#include <cstdlib>

#include "../../core/engine.h"
#include "fixtures.h"
#include "test.h"

using namespace fdm;

namespace {

std::string env(const char* name, const char* fallback = "") {
    const char* v = std::getenv(name);
    return v ? v : fallback;
}

int32_t connect_test() {
    return Engine::instance().connect(1, env("FDM_TEST_SERVER"), env("FDM_TEST_DATABASE", "fourd_test"),
                                      env("FDM_TEST_USER", "fourd"), env("FDM_TEST_PASSWORD"));
}

void exec_ok(int32_t c, const std::string& sql) {
    Engine& e = Engine::instance();
    e.execute(c, sql);
    if (e.error_code(c) != 0) std::cerr << "  SQL failed: " << sql << " -> " << e.error_string(c) << "\n";
    CHECK_EQ(e.error_code(c), 0);
}

}  // namespace

LIVE_TEST_CASE("live: connect, utf8mb4, close") {
    Engine& e = Engine::instance();
    int32_t c = connect_test();
    if (c == 0) std::cerr << "  connect failed: " << e.last_connect_failure(1) << "\n";
    CHECK(c != 0);
    CHECK_EQ(e.last_connect_failure(1), std::string());
    int32_t s = e.select(c, "SELECT @@character_set_client, @@character_set_results, @@character_set_connection");
    CHECK(s != 0);
    CHECK_EQ(e.next_row(s), 1);
    CHECK_EQ(e.get_text(s, 0), std::string("utf8mb4"));
    CHECK_EQ(e.get_text(s, 1), std::string("utf8mb4"));
    CHECK_EQ(e.get_text(s, 2), std::string("utf8mb4"));
    e.close_select(s);
    e.close(c);
    CHECK(!e.is_connection(c));
}

LIVE_TEST_CASE("live: connection failures return 0 with a reason") {
    Engine& e = Engine::instance();
    int32_t c = e.connect(7, env("FDM_TEST_SERVER"), "fourd_test", env("FDM_TEST_USER", "fourd"), "wrong-password");
    CHECK_EQ(c, 0);
    CHECK(e.last_connect_failure(7).find("Access denied") != std::string::npos);
    CHECK_EQ(e.last_connect_failure(8), std::string());  // other contexts unaffected
    c = e.connect(7, "127.0.0.1:abc", "", "", "");
    CHECK_EQ(c, 0);
    CHECK(e.last_connect_failure(7).find("Invalid port") != std::string::npos);
    c = e.connect(7, "127.0.0.1:1", "", "x", "y");  // nothing listens on port 1
    CHECK_EQ(c, 0);
    CHECK(!e.last_connect_failure(7).empty());
    c = e.connect(7, env("FDM_TEST_SERVER"), "no_such_database_xyz", env("FDM_TEST_USER", "fourd"),
                  env("FDM_TEST_PASSWORD"));
    CHECK_EQ(c, 0);
    CHECK(!e.last_connect_failure(7).empty());
    // A later success clears the stale failure text.
    c = e.connect(7, env("FDM_TEST_SERVER"), env("FDM_TEST_DATABASE", "fourd_test"), env("FDM_TEST_USER", "fourd"),
                  env("FDM_TEST_PASSWORD"));
    CHECK(c != 0);
    CHECK_EQ(e.last_connect_failure(7), std::string());
    e.close(c);
}

LIVE_TEST_CASE("live: host:port suffix") {
    Engine& e = Engine::instance();
    std::string server = env("FDM_TEST_SERVER");
    if (server.find(':') == std::string::npos) server += ":" + env("FDM_TEST_PORT", "3306");
    int32_t c = e.connect(1, server, "fourd_test", env("FDM_TEST_USER", "fourd"), env("FDM_TEST_PASSWORD"));
    CHECK(c != 0);
    e.close(c);
}

LIVE_TEST_CASE("live: all eight parameter types round trip") {
    Engine& e = Engine::instance();
    int32_t c = connect_test();
    CHECK(c != 0);
    exec_ok(c, "DROP TABLE IF EXISTS p8");
    exec_ok(c,
            "CREATE TABLE p8 (i SMALLINT, l INT, r DOUBLE, s VARCHAR(255), t LONGTEXT, d DATE, p LONGBLOB, b "
            "LONGBLOB) CHARACTER SET utf8mb4");
    std::string png = read_fixture("sample.png");
    std::string blob("\x00\x7F\x80\xFF", 4);
    e.add_parameter(c, "%1", BoundValue::make_int16(-32768));
    e.add_parameter(c, "%2", BoundValue::make_int32(2147483647));
    e.add_parameter(c, "%3", BoundValue::make_real(-1234.5625));
    e.add_parameter(c, "%4", BoundValue::make_text("O'Reilly \\ \"x\" 日本語"));
    e.add_parameter(c, "%5", BoundValue::make_text("😀 𠮷 e\xCC\x81"));
    e.add_parameter(c, "%6", BoundValue::make_date(29, 2, 2024));
    e.add_parameter(c, "%7", BoundValue::make_bytes(png));
    e.add_parameter(c, "%8", BoundValue::make_bytes(blob));
    CHECK_EQ(e.pending_parameter_count(c), 8u);
    exec_ok(c, "INSERT INTO p8 VALUES (%1, %2, %3, %4, %5, %6, %7, %8)");
    CHECK_EQ(e.pending_parameter_count(c), 0u);  // consumed

    int32_t s = e.select(c, "SELECT i, l, r, s, t, d, p, b FROM p8");
    CHECK(s != 0);
    CHECK_EQ(e.field_count(s), 8);
    CHECK_EQ(e.field_name(s, 0), std::string("i"));
    CHECK_EQ(e.field_name(s, 7), std::string("b"));
    CHECK_EQ(e.next_row(s), 1);
    CHECK_EQ(e.get_integer(s, 0), -32768);
    CHECK_EQ(e.get_longint(s, 1), 2147483647);
    CHECK_EQ(e.get_real(s, 2), -1234.5625);
    CHECK_EQ(e.get_text(s, 3), std::string("O'Reilly \\ \"x\" 日本語"));
    CHECK_EQ(e.get_text(s, 4), std::string("😀 𠮷 e\xCC\x81"));
    DateParts d = e.get_date(s, 5);
    CHECK_EQ(d.day, 29); CHECK_EQ(d.month, 2); CHECK_EQ(d.year, 2024);
    std::string pic;
    ImageFormat f;
    CHECK(e.get_picture(s, 6, pic, f));
    CHECK(f == ImageFormat::png);
    CHECK(pic == png);
    std::string got = e.get_blob(s, 7);
    CHECK_EQ(got.size(), 4u);
    CHECK(got == blob);
    CHECK_EQ(e.error_code(c), 0);
    CHECK_EQ(e.next_row(s), 0);
    CHECK_EQ(e.next_row(s), 0);  // stays exhausted
    e.close_select(s);
    exec_ok(c, "DROP TABLE p8");
    e.close(c);
}

LIVE_TEST_CASE("live: repeated key, SQL-looking values, placeholders in literals") {
    Engine& e = Engine::instance();
    int32_t c = connect_test();
    e.add_parameter(c, "%1", BoundValue::make_text("x' OR '1'='1"));
    int32_t s = e.select(c, "SELECT %1 = %1, '%1', %1 /* %1 */");
    CHECK(s != 0);
    CHECK_EQ(e.next_row(s), 1);
    CHECK_EQ(e.get_longint(s, 0), 1);
    CHECK_EQ(e.get_text(s, 1), std::string("%1"));
    CHECK_EQ(e.get_text(s, 2), std::string("x' OR '1'='1"));
    e.close_select(s);

    // Injection attempt through a value is inert.
    exec_ok(c, "DROP TABLE IF EXISTS inj");
    exec_ok(c, "CREATE TABLE inj (name VARCHAR(50))");
    exec_ok(c, "INSERT INTO inj VALUES ('alice'), ('bob')");
    e.add_parameter(c, "%1", BoundValue::make_text("nobody' OR '1'='1"));
    s = e.select(c, "SELECT COUNT(*) FROM inj WHERE name = %1");
    CHECK_EQ(e.next_row(s), 1);
    CHECK_EQ(e.get_longint(s, 0), 0);
    e.close_select(s);
    e.add_parameter(c, "%1", BoundValue::make_text("x'); DROP TABLE inj; --"));
    e.execute(c, "INSERT INTO inj VALUES (%1)");
    CHECK_EQ(e.error_code(c), 0);
    s = e.select(c, "SELECT COUNT(*) FROM inj");
    CHECK_EQ(e.next_row(s), 1);
    CHECK_EQ(e.get_longint(s, 0), 3);
    e.close_select(s);
    exec_ok(c, "DROP TABLE inj");
    e.close(c);
}

LIVE_TEST_CASE("live: parameter replacement, missing key, empty key, Integer range") {
    Engine& e = Engine::instance();
    int32_t c = connect_test();
    e.add_parameter(c, "%1", BoundValue::make_int32(1));
    e.add_parameter(c, "%1", BoundValue::make_int32(2));  // replaces
    int32_t s = e.select(c, "SELECT %1");
    CHECK_EQ(e.next_row(s), 1);
    CHECK_EQ(e.get_longint(s, 0), 2);
    e.close_select(s);

    // Unregistered placeholder stays literal -> server error, select ID 0.
    s = e.select(c, "SELECT %9");
    CHECK_EQ(s, 0);
    CHECK(e.error_code(c) > 0);
    CHECK(!e.error_string(c).empty());

    e.add_parameter(c, "", BoundValue::make_int32(1));
    CHECK_EQ(e.error_code(c), kErrInvalidKey);
    CHECK_EQ(e.pending_parameter_count(c), 0u);

    e.add_parameter(c, "%1", BoundValue::make_int16(40000));
    CHECK_EQ(e.error_code(c), kErrParameterRange);
    CHECK_EQ(e.pending_parameter_count(c), 0u);

    // Registrations are consumed even when the statement fails.
    e.add_parameter(c, "%1", BoundValue::make_int32(1));
    e.execute(c, "THIS IS NOT SQL %1");
    CHECK(e.error_code(c) > 0);
    CHECK_EQ(e.pending_parameter_count(c), 0u);
    // ... and a later success clears the error.
    e.execute(c, "DO 1");
    CHECK_EQ(e.error_code(c), 0);
    CHECK_EQ(e.error_string(c), std::string());
    e.close(c);
}

LIVE_TEST_CASE("live: zero, one and many rows; metadata; field index bounds") {
    Engine& e = Engine::instance();
    int32_t c = connect_test();
    int32_t s = e.select(c, "SELECT 1 AS a FROM DUAL WHERE 1 = 0");
    CHECK(s != 0);
    CHECK_EQ(e.field_count(s), 1);
    CHECK_EQ(e.next_row(s), 0);
    e.get_text(s, 0);
    CHECK_EQ(e.error_code(c), kErrNoCurrentRow);
    e.close_select(s);

    s = e.select(c, "SELECT seq, CONCAT('row', seq) AS label FROM seq_1_to_1000");
    if (s == 0) {
        // Not MariaDB (no SEQUENCE engine): build rows with a recursive CTE.
        s = e.select(c,
                     "WITH RECURSIVE r(seq) AS (SELECT 1 UNION ALL SELECT seq + 1 FROM r WHERE seq < 1000) "
                     "SELECT seq, CONCAT('row', seq) AS label FROM r");
    }
    CHECK(s != 0);
    CHECK_EQ(e.field_name(s, 1), std::string("label"));
    e.get_text(s, 0);
    CHECK_EQ(e.error_code(c), kErrNoCurrentRow);  // before first NextRow
    int rows = 0;
    while (e.next_row(s) == 1) {
        ++rows;
        if (rows == 1) CHECK_EQ(e.get_longint(s, 0), 1);
        if (rows == 1000) CHECK_EQ(e.get_text(s, 1), std::string("row1000"));
    }
    CHECK_EQ(rows, 1000);
    e.field_name(s, 2);
    CHECK_EQ(e.error_code(c), kErrFieldIndex);
    e.field_name(s, -1);
    CHECK_EQ(e.error_code(c), kErrFieldIndex);
    e.close_select(s);

    // A statement without a result set through MySQL_Select: zero fields.
    s = e.select(c, "DO 1");
    CHECK(s != 0);
    CHECK_EQ(e.field_count(s), 0);
    CHECK_EQ(e.next_row(s), 0);
    e.close_select(s);
    e.close(c);
}

LIVE_TEST_CASE("live: numeric boundaries, overflow, NULL, malformed") {
    Engine& e = Engine::instance();
    int32_t c = connect_test();
    int32_t s = e.select(c,
                         "SELECT CAST(32767 AS SIGNED), CAST(-32769 AS SIGNED), 2147483647, 4294967295, "
                         "CAST(18446744073709551615 AS UNSIGNED), NULL, 'abc', CAST(1.5 AS DECIMAL(10,2)), "
                         "CAST(12345678901234567890.123 AS DECIMAL(40,3)), CAST(0.1 AS DOUBLE), CAST(0.5 AS FLOAT)");
    CHECK(s != 0);
    CHECK_EQ(e.next_row(s), 1);
    CHECK_EQ(e.get_integer(s, 0), 32767);
    CHECK_EQ(e.error_code(c), 0);
    CHECK_EQ(e.get_integer(s, 1), 0);
    CHECK_EQ(e.error_code(c), kErrOverflow);
    CHECK_EQ(e.get_longint(s, 1), -32769);
    CHECK_EQ(e.error_code(c), 0);
    CHECK_EQ(e.get_longint(s, 2), 2147483647);
    CHECK_EQ(e.get_longint(s, 3), 0);
    CHECK_EQ(e.error_code(c), kErrOverflow);
    CHECK_EQ(e.get_real(s, 3), 4294967295.0);
    CHECK_EQ(e.get_longint(s, 4), 0);
    CHECK_EQ(e.error_code(c), kErrOverflow);
    CHECK_EQ(e.get_real(s, 4), 18446744073709551615.0);
    CHECK_EQ(e.get_longint(s, 5), 0);
    CHECK_EQ(e.error_code(c), kErrNullValue);
    CHECK_EQ(e.get_text(s, 5), std::string());
    CHECK_EQ(e.error_code(c), kErrNullValue);
    CHECK_EQ(e.get_real(s, 5), 0.0);
    CHECK_EQ(e.error_code(c), kErrNullValue);
    CHECK_EQ(e.get_longint(s, 6), 0);
    CHECK_EQ(e.error_code(c), kErrConversion);
    CHECK_EQ(e.get_text(s, 6), std::string("abc"));
    CHECK_EQ(e.error_code(c), 0);
    CHECK_EQ(e.get_real(s, 7), 1.5);
    CHECK_EQ(e.get_longint(s, 7), 1);
    CHECK_EQ(e.get_text(s, 8), std::string("12345678901234567890.123"));
    CHECK_EQ(e.get_real(s, 8), 12345678901234567890.123);
    CHECK_EQ(e.get_real(s, 9), 0.1);
    CHECK_EQ(e.get_real(s, 10), 0.5);
    e.close_select(s);

    // Empty string vs NULL are distinguishable through the error code.
    s = e.select(c, "SELECT '', NULL");
    CHECK_EQ(e.next_row(s), 1);
    CHECK_EQ(e.get_text(s, 0), std::string());
    CHECK_EQ(e.error_code(c), 0);
    CHECK_EQ(e.get_text(s, 1), std::string());
    CHECK_EQ(e.error_code(c), kErrNullValue);
    e.close_select(s);
    e.close(c);
}

LIVE_TEST_CASE("live: date and time types, both protocols") {
    Engine& e = Engine::instance();
    int32_t c = connect_test();
    exec_ok(c, "SET SESSION sql_mode = ''");  // allow zero dates for this test
    exec_ok(c, "DROP TABLE IF EXISTS dt");
    exec_ok(c,
            "CREATE TABLE dt (d DATE, dtm DATETIME(6), ts TIMESTAMP NULL, t TIME, tn TIME, z DATE, n DATE)");
    exec_ok(c,
            "INSERT INTO dt VALUES ('2024-02-29', '1999-12-31 23:59:58.123456', '2021-06-07 08:09:10', "
            "'838:59:59', '-01:30:15', '0000-00-00', NULL)");
    for (int protocol = 0; protocol < 2; ++protocol) {
        // protocol 0: text protocol; protocol 1: prepared statement (binary protocol).
        if (protocol == 1) e.add_parameter(c, "%1", BoundValue::make_int32(1));
        int32_t s = e.select(c, protocol == 0 ? "SELECT d, dtm, ts, t, tn, z, n FROM dt"
                                               : "SELECT d, dtm, ts, t, tn, z, n FROM dt WHERE %1 = 1");
        CHECK(s != 0);
        CHECK_EQ(e.next_row(s), 1);
        DateParts d = e.get_date(s, 0);
        CHECK_EQ(d.day, 29); CHECK_EQ(d.month, 2); CHECK_EQ(d.year, 2024);
        d = e.get_date(s, 1);
        CHECK_EQ(d.day, 31); CHECK_EQ(d.month, 12); CHECK_EQ(d.year, 1999);
        TimeParts t = e.get_time(s, 1);
        CHECK_EQ(t.hour, 23); CHECK_EQ(t.minute, 59); CHECK_EQ(t.second, 58);
        t = e.get_time(s, 2);
        CHECK_EQ(t.hour, 8); CHECK_EQ(t.minute, 9); CHECK_EQ(t.second, 10);
        t = e.get_time(s, 3);
        CHECK_EQ(t.hour, 838); CHECK_EQ(t.minute, 59); CHECK_EQ(t.second, 59);
        t = e.get_time(s, 4);
        CHECK_EQ(t.hour, -1); CHECK_EQ(t.minute, -30); CHECK_EQ(t.second, -15);
        d = e.get_date(s, 5);
        CHECK_EQ(e.error_code(c), 0);
        CHECK_EQ(d.day, 0); CHECK_EQ(d.month, 0); CHECK_EQ(d.year, 0);
        d = e.get_date(s, 6);
        CHECK_EQ(e.error_code(c), kErrNullValue);
        e.get_date(s, 3);
        CHECK_EQ(e.error_code(c), kErrInvalidDateTime);
        e.get_time(s, 0);
        CHECK_EQ(e.error_code(c), kErrInvalidDateTime);
        e.close_select(s);
    }
    exec_ok(c, "DROP TABLE dt");
    e.close(c);
}

LIVE_TEST_CASE("live: BLOB empty, binary, large (long data path)") {
    Engine& e = Engine::instance();
    int32_t c = connect_test();
    exec_ok(c, "DROP TABLE IF EXISTS bl");
    exec_ok(c, "CREATE TABLE bl (id INT, b LONGBLOB)");
    std::string binary;
    for (int i = 0; i < 256; ++i) binary.push_back(static_cast<char>(i));
    std::string large(3 * 1024 * 1024 + 17, '\0');
    for (std::size_t i = 0; i < large.size(); ++i) large[i] = static_cast<char>((i * 131) & 0xFF);
    e.add_parameter(c, "%1", BoundValue::make_bytes(std::string()));
    exec_ok(c, "INSERT INTO bl VALUES (1, %1)");
    e.add_parameter(c, "%1", BoundValue::make_bytes(binary));
    exec_ok(c, "INSERT INTO bl VALUES (2, %1)");
    e.add_parameter(c, "%1", BoundValue::make_bytes(large));
    exec_ok(c, "INSERT INTO bl VALUES (3, %1)");
    exec_ok(c, "INSERT INTO bl VALUES (4, NULL)");
    for (int protocol = 0; protocol < 2; ++protocol) {
        if (protocol == 1) e.add_parameter(c, "%0", BoundValue::make_int32(0));
        int32_t s = e.select(c, protocol == 0 ? "SELECT b FROM bl ORDER BY id" : "SELECT b FROM bl WHERE %0 = 0 ORDER BY id");
        CHECK_EQ(e.next_row(s), 1);
        CHECK_EQ(e.get_blob(s, 0).size(), 0u);
        CHECK_EQ(e.error_code(c), 0);
        CHECK_EQ(e.next_row(s), 1);
        CHECK(e.get_blob(s, 0) == binary);
        CHECK_EQ(e.next_row(s), 1);
        CHECK(e.get_blob(s, 0) == large);
        CHECK_EQ(e.next_row(s), 1);
        CHECK_EQ(e.get_blob(s, 0).size(), 0u);
        CHECK_EQ(e.error_code(c), kErrNullValue);
        e.close_select(s);
    }
    exec_ok(c, "DROP TABLE bl");
    e.close(c);
}

LIVE_TEST_CASE("live: picture formats round trip; malformed/empty/NULL rejected") {
    Engine& e = Engine::instance();
    int32_t c = connect_test();
    exec_ok(c, "DROP TABLE IF EXISTS pics");
    exec_ok(c, "CREATE TABLE pics (id INT, img LONGBLOB)");
    const char* files[] = {"sample.png", "sample.pdf", "sample.svg", "sample.tif", "sample.bmp", "sample.jpg", "sample.gif"};
    const ImageFormat formats[] = {ImageFormat::png, ImageFormat::pdf, ImageFormat::svg, ImageFormat::tiff,
                                   ImageFormat::bmp, ImageFormat::jpeg, ImageFormat::gif};
    for (int i = 0; i < 7; ++i) {
        e.add_parameter(c, "%1", BoundValue::make_int32(i));
        e.add_parameter(c, "%2", BoundValue::make_bytes(read_fixture(files[i])));
        exec_ok(c, "INSERT INTO pics VALUES (%1, %2)");
    }
    exec_ok(c, "INSERT INTO pics VALUES (100, ''), (101, NULL), (102, 'not an image')");
    int32_t s = e.select(c, "SELECT img FROM pics ORDER BY id");
    for (int i = 0; i < 7; ++i) {
        CHECK_EQ(e.next_row(s), 1);
        std::string bytes;
        ImageFormat f;
        CHECK(e.get_picture(s, 0, bytes, f));
        CHECK(f == formats[i]);
        CHECK(bytes == read_fixture(files[i]));
    }
    std::string bytes;
    ImageFormat f;
    CHECK_EQ(e.next_row(s), 1);
    CHECK(!e.get_picture(s, 0, bytes, f));
    CHECK_EQ(e.error_code(c), kErrPictureFormat);
    CHECK_EQ(e.next_row(s), 1);
    CHECK(!e.get_picture(s, 0, bytes, f));
    CHECK_EQ(e.error_code(c), kErrNullValue);
    CHECK_EQ(e.next_row(s), 1);
    CHECK(!e.get_picture(s, 0, bytes, f));
    CHECK_EQ(e.error_code(c), kErrPictureFormat);
    e.close_select(s);
    exec_ok(c, "DROP TABLE pics");
    e.close(c);
}

LIVE_TEST_CASE("live: lifecycle - close with active selects, repeated close, invalid IDs") {
    Engine& e = Engine::instance();
    std::size_t base_conns = e.connection_count();
    std::size_t base_selects = e.select_count();
    int32_t c = connect_test();
    int32_t s1 = e.select(c, "SELECT 1");
    int32_t s2 = e.select(c, "SELECT 2");
    CHECK(s1 != 0 && s2 != 0 && s1 != s2 && s1 != c && s2 != c);
    CHECK_EQ(e.select_count(), base_selects + 2);
    // Two cursors interleaved on one connection, and a statement in between.
    CHECK_EQ(e.next_row(s1), 1);
    e.execute(c, "DO 1");
    CHECK_EQ(e.next_row(s2), 1);
    CHECK_EQ(e.get_longint(s1, 0), 1);
    CHECK_EQ(e.get_longint(s2, 0), 2);

    e.close(c);
    CHECK_EQ(e.connection_count(), base_conns);
    CHECK_EQ(e.select_count(), base_selects);
    CHECK_EQ(e.next_row(s1), 0);          // invalidated, no crash
    CHECK_EQ(e.field_count(s2), 0);
    CHECK_EQ(e.get_text(s1, 0), std::string());
    e.close_select(s1);                   // safe after connection close
    e.close(c);                           // repeated close is a no-op
    CHECK_EQ(e.error_code(c), kErrInvalidConnection);
    CHECK_EQ(e.error_string(c), std::string("Invalid connection ID"));
    CHECK_EQ(e.select(c, "SELECT 1"), 0);
    e.execute(c, "DO 1");
    e.add_parameter(c, "%1", BoundValue::make_int32(1));
    CHECK_EQ(e.next_row(0), 0);
    CHECK_EQ(e.next_row(-5), 0);
    e.close_select(123456789);

    // IDs are not reused.
    int32_t c2 = connect_test();
    CHECK(c2 > s2);
    // A connection ID is not accepted as a select ID.
    CHECK_EQ(e.field_count(c2), 0);
    e.close(c2);
}

LIVE_TEST_CASE("live: errors are per connection and cleared by success") {
    Engine& e = Engine::instance();
    int32_t a = connect_test();
    int32_t b = connect_test();
    e.execute(a, "SELECT * FROM no_such_table_abc");
    CHECK_EQ(e.error_code(a), 1146);
    CHECK(e.error_string(a).find("no_such_table_abc") != std::string::npos);
    CHECK_EQ(e.error_code(b), 0);
    e.execute(b, "BROKEN");
    CHECK_EQ(e.error_code(b), 1064);
    CHECK_EQ(e.error_code(a), 1146);  // unchanged by b
    CHECK_EQ(e.error_code(a), 1146);  // reading does not clear
    int32_t s = e.select(a, "SELECT 1");
    CHECK(s != 0);
    CHECK_EQ(e.error_code(a), 0);
    e.close_select(s);
    // Japanese text in an error message survives (UTF-8).
    e.execute(a, "SELECT * FROM 存在しない表");
    CHECK(e.error_string(a).find("存在しない表") != std::string::npos);
    e.close(a);
    e.close(b);
}

LIVE_TEST_CASE("live: Unicode identifiers, values and long text") {
    Engine& e = Engine::instance();
    int32_t c = connect_test();
    exec_ok(c, "DROP TABLE IF EXISTS `表`");
    exec_ok(c, "CREATE TABLE `表` (`名前` LONGTEXT) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin");
    std::string big;
    for (int i = 0; i < 100000; ++i) big += "日本語😀𠮷";
    const std::string values[] = {"", "日本語", "😀👍🏽", "𠮷野家", "e\xCC\x81", big};
    for (const auto& v : values) {
        e.add_parameter(c, "%1", BoundValue::make_text(v));
        exec_ok(c, "INSERT INTO `表` (`名前`) VALUES (%1)");
    }
    int32_t s = e.select(c, "SELECT `名前` FROM `表`");
    CHECK_EQ(e.field_name(s, 0), std::string("名前"));
    for (const auto& v : values) {
        CHECK_EQ(e.next_row(s), 1);
        CHECK(e.get_text(s, 0) == v);
    }
    e.close_select(s);
    exec_ok(c, "DROP TABLE `表`");
    e.close(c);
}

LIVE_TEST_CASE("live: shutdown releases everything") {
    Engine& e = Engine::instance();
    int32_t c = connect_test();
    e.select(c, "SELECT 1");
    e.shutdown();
    CHECK_EQ(e.connection_count(), 0u);
    CHECK_EQ(e.select_count(), 0u);
    CHECK(!e.is_connection(c));
}

// FDM_TEST_EXPECT_TLS=1: the server offers TLS, so the "preferred" policy must
// encrypt (with an unverified, e.g. self-signed, certificate).
// FDM_TEST_EXPECT_TLS=0: the server has no TLS, so the connection must still
// succeed in plaintext. Unset: the TLS state is only reported.
LIVE_TEST_CASE("live: TLS preferred policy") {
    Engine& e = Engine::instance();
    int32_t c = connect_test();
    CHECK(c != 0);
    int32_t s = e.select(c, "SHOW SESSION STATUS LIKE 'Ssl_cipher'");
    CHECK(s != 0);
    CHECK_EQ(e.next_row(s), 1);
    std::string cipher = e.get_text(s, 1);
    e.close_select(s);
    e.close(c);
    std::string expect = env("FDM_TEST_EXPECT_TLS");
    std::cout << "  Ssl_cipher = \"" << cipher << "\"\n";
    if (expect == "1") CHECK(!cipher.empty());
    if (expect == "0") CHECK(cipher.empty());
}
