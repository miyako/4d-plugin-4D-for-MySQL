# Validation record

Layers follow the template's
[qualification matrix](../4d-plugin-template/docs/plugin-pipeline.md#qualification-and-evidence):
a build target or a native test is not 4D host qualification.

## Evidence so far

Environment: Linux x86_64 (Ubuntu 24.04), GCC 13.3, CMake, MariaDB server
10.11.14, MariaDB Connector/C v3.4.9 built from the pinned submodule with
the plugin's own CMake options. Connector/C is always linked statically
(see `docs/licensing.md`).

| Layer | Configuration | Result |
|---|---|---|
| Native units (31 tests) | lexer, UTF-16/UTF-8, numeric/date/time conversion, picture priority and validation (all 7 fixture formats, truncated files), server-address parsing | pass |
| Live backend, engine level (16 tests) | static Connector/C + **bundled OpenSSL 3.5.10** built by `BundledOpenSSL.cmake` (`-DMYSQL_BUNDLED_OPENSSL=ON`, fresh download, SHA-256 verified); server **with** TLS, `FDM_TEST_EXPECT_TLS=1`: `Ssl_cipher = TLS_AES_256_GCM_SHA384`. `ldd` shows no OpenSSL or Connector/C shared library. | pass |
| Live backend, engine level | static Connector/C + system OpenSSL 3.0.13, server with TLS, and server **without** TLS (plaintext fallback) | pass |
| `ctest` | the target the generated workflow runs (`fdm_native_tests`, live tests skipped without a server) | pass |
| Sanitizers | Debug, AddressSanitizer + UndefinedBehaviorSanitizer + LeakSanitizer, all 47 tests | pass, no reports |
| Bundled OpenSSL cache | second configure reuses the stamped build (0.2 s) | pass |
| Generated pipeline | `generate_plugin_pipeline.py --check` from the pinned template `283640d`; the six generated test suites the workflow runs (`test_package`, `test_release_checks`, `test_sign_package`, `test_publish_release`, `test_verify_release`, `test_pipeline_contract`) | pass |
| 4D adapter | `g++ -fsyntax-only -Wall -Wextra` against the pinned SDK headers with macOS defines | compiles, no warnings |

The live tests cover: connect/close, wrong password, bad port, unreachable
port, unknown database, `host:port`; all eight parameter types round trip;
repeated keys; placeholders inside literals and comments; value-based SQL
injection attempts (inert); key replacement and consumption; empty key and
Integer range errors; zero/one/1000 rows; field metadata and index bounds;
statements without a result set via `MySQL_Select`; signed boundaries,
unsigned/BIGINT overflow, DECIMAL beyond double precision, NULL vs. empty
string; `DATE`, `DATETIME(6)`, `TIMESTAMP`, `TIME` (838 h, negative), zero
date and NULL date through both the text and the binary protocol; empty,
256-value and 3 MiB BLOBs (long-data path) through both protocols; all seven
image formats byte-identical round trip; malformed, empty and NULL images;
two interleaved cursors on one connection; closing a connection with active
selects; repeated close; invalid IDs; ID non-reuse; per-connection error
isolation; Japanese identifiers and server messages; supplementary-plane
characters, combining marks and long text; plugin shutdown.

To reproduce:

```bash
cmake -S mysql -B build/linux -DMYSQL_BUNDLED_OPENSSL=ON
cmake --build build/linux --target fdm_native_tests
FDM_TEST_SERVER=127.0.0.1 FDM_TEST_USER=fourd FDM_TEST_PASSWORD=... FDM_TEST_DATABASE=fourd_test ./build/linux/fdm_native_tests
```

Optional: `FDM_TEST_EXPECT_TLS=1` (server offers TLS) or `=0` (it does not)
turns the TLS report into an assertion. A test name substring may be passed
as the first argument to filter.

## Not yet established

| Gate | Status |
|---|---|
| macOS universal build (x86_64 + arm64) of the plugin, including the two-architecture OpenSSL build and `lipo` merge | not built (no macOS host in this session); first proof is the generated **Build and Test** run |
| Windows x64 build of the plugin (MSVC, Schannel, `/MT`) and the PE import check | not built (no Windows host in this session); first proof is the generated **Build and Test** run |
| 4D host (tool4d) tests: `test_offline`, `test_manual_examples_live` and the other live methods | written, **never run**; 4D syntax unverified |
| Negative runner proof (`ASSERT(False)` suppresses `PASS`) | not done |
| Output-parameter write-back for `&L`, `&8`, `&T` (`PA_SetUnistring` on `PA_GetStringParameter`), `&P` and `&O` (`PA_SetBlobHandleParameter`: the SDK documentation says the old BLOB is disposed, while `4DPluginAPI.c` only replaces the handle, so check for a leak) | unverified in a host |
| `PICTURE TO BLOB` via `PA_ExecuteCommandByID(692)` for the PNG fallback; ownership of `PA_GetPictureData` descriptor strings | unverified in a host |
| Byte-identical extraction of each embedded format from a real 4D Picture; vector PDF/SVG import | unverified in a host |
| MySQL 8.0 `caching_sha2_password`, current MySQL 8.4/9.x, current MariaDB LTS (11.4/11.8) | not tested (only MariaDB 10.11) |
| Empty `constants.xlf` (no constants) accepted by 4D | unverified in a host |
| Packaging checks (`otool -L` system-only, no `LC_RPATH`, `lipo -archs`, PE imports system-only) | enforced by the generated staging; not yet run |
| `actionlint` on the generated workflows | not run (the tool could not be installed in this session; the template marks it optional) |
| Workflows on GitHub Actions | generated and committed; no run yet |
| Counsel review of the static-linking relink offer | not done (see `docs/licensing.md`) |
| Signing, notarization, Gatekeeper | not done |
| Native Intel macOS host | not done |
| Manual examples from the 2004 guide | reproduced in `test_manual_examples_live` (Select session, Execute with four parameter types, NextRow loop, FieldCount/GetFieldName, error path); **never run** |
