# Validation record

Layers follow the template's
[qualification matrix](../4d-plugin-template/docs/plugin-pipeline.md#qualification-and-evidence):
a build target or a native test is not 4D host qualification.

## Release v0.1.2

Published 2026-12-21 from source commit
[`6cd05235`](https://github.com/miyako/4d-plugin-4D-for-MySQL/commit/6cd05235b3ba45059d84c1ecd049e438c9d381b0)
(`chore: bump version to 0.1.2`) by the **Build** workflow. This is the first
release whose Windows binary is code-signed; `v0.1.1` predates the Windows
signing job.

| Check | Result |
|---|---|
| Release state | [`v0.1.2`](https://github.com/miyako/4d-plugin-4D-for-MySQL/releases/tag/v0.1.2): `draft: false`, `prerelease: false` |
| Assets | `mysql-0.1.2.zip`, `mysql-0.1.2.dmg`, `SHA256SUMS`, `PROVENANCE.json`, `zip-notarization.json`, `dmg-notarization.json` |
| Notarization | `zip-notarization.json`: `status: Accepted` (`0c35e243…9179`); `dmg-notarization.json`: `status: Accepted` (`1dce201a…d720`) |
| macOS signature | `codesign --verify --strict` valid on `mysql.bundle`; `Authority=Developer ID Application`, `TeamIdentifier=Y69CWUC25B`, hardened runtime |
| Windows signing | **Authenticode signed.** `mysql.4DX` in `mysql-0.1.2.zip`: `osslsigncode verify` reports current = calculated message digest (SHA-256 `857227ce…7746`), signer `CN=株式会社フォーディー・ジャパン` (Microsoft ID Verified CS EOC CA 03, Microsoft Trusted Signing), RFC 3161 timestamp 2026-12-21 08:28:16 UTC from `Microsoft Public RSA Timestamping CA 2020` |
| Payload | `mysql.bundle` with `Contents/MacOS/mysql` (Mach-O universal: x86_64, arm64) and `Contents/Windows64/mysql.4DX` (PE32+ x86-64) |

The signing certificate is a short-lived EOC certificate (valid 2026-12-20 to
2026-12-23), so the RFC 3161 timestamp, not the certificate lifetime, carries
the long-term validity of the signature.

Both platforms were re-verified from the published asset, and the listing on
[miyako.github.io](https://miyako.github.io) is gated on this check
(`scripts/verify_signing.py`).

## Release v0.1.1

Published 2026-12-05 from source commit
[`d57c38e`](https://github.com/miyako/4d-plugin-4D-for-MySQL/commit/d57c38e5d5cff10d085c0412e5baee2b07a46cdc)
by the **Build** workflow,
[run 47506717255](https://github.com/miyako/4d-plugin-4D-for-MySQL/actions/runs/47506717255).
All jobs succeeded: `authorize`, `build / test` (macOS and Windows),
`build / package-layout`, `sign-package`, `publish`.

| Check | Result |
|---|---|
| Release state | [`v0.1.1`](https://github.com/miyako/4d-plugin-4D-for-MySQL/releases/tag/v0.1.1): `draft: false`, `prerelease: false`; tag `v0.1.1` → `d57c38e` |
| Assets | `mysql-0.1.1.zip`, `mysql-0.1.1.dmg`, `SHA256SUMS`, `PROVENANCE.json`, `zip-notarization.json`, `dmg-notarization.json` |
| Notarization | ZIP and DMG receipts both `Accepted` |
| Downloaded ZIP | SHA-256 `d109b030…c4c38a` matches `SHA256SUMS` |
| Payload | `mysql.bundle` with `Contents/MacOS/mysql` (Mach-O universal: x86_64, arm64), `Contents/Windows64/mysql.4DX` (PE32+ x86-64), `Resources/manifest.json`, `Resources/constants.xlf`, `Info.plist`; plus `LICENSE`, `SDK-LICENSE.md`, `THIRD-PARTY-NOTICES/` (3 files), `THIRD-PARTY.json`, `PROVENANCE.json`, `BUILD-PROVENANCE.json` |
| `THIRD-PARTY.json` | `linkage: static`, components `mariadb-connector-c`, `openssl`, `zlib`, `copyleft_acknowledged: LGPL-2.1-or-later`, corresponding-source statement naming `d57c38e` |
| Windows imports (re-read from the downloaded 4DX with `scripts/package.py`) | `ADVAPI32`, `CRYPT32`, `KERNEL32`, `SHLWAPI`, `Secur32`, `WS2_32`, `bcrypt`: system DLLs only, no Visual C++ runtime (static CRT confirmed) |
| Windows signing | **unsigned** (no Authenticode; the template's policy). The macOS signature does not cover the 4DX. |

Build environment of that run:

| | macOS | Windows |
|---|---|---|
| Runner image | `macos-26-arm64` (20261130.0538.1) | `windows-2025-vs2026` (20261129.326.1) |
| Compiler | AppleClang 21.0.0 | MSVC 19.52.37029 |
| Native tests (`ctest`, live tests skipped) | pass | pass |
| tool4d | 21.0, latest build at run time (the action does not log the build number), arm64 | 21.0, latest build at run time, x64 |
| `test_all` | `test_offline` ran and printed `PASS`; live methods skipped (no server) | same |

What the offline host run exercised, on both platforms: the plugin loads in
4D with its manifest and the empty `constants.xlf`; every command with an
invalid ID; output-parameter write-back of empty values for `&T`, `&L`, `&8`
(Real), `&O` (BLOB) and the date/time `&L` triples, over stale values;
the Picture output left unchanged; and `MySQL_Connect` failures through the
statically linked Connector/C (bad port, refused connection) with
`MySQL_LastConnectFailure`. **Caveat:** the negative runner proof (a failing
`ASSERT` suppresses `PASS` in headless tool4d) has not been done, so these
results are not yet conclusive.

## Evidence so far (Linux, before the release)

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
| Negative runner proof (`ASSERT(False)` suppresses `PASS` in headless tool4d) | not done; needed before the offline `PASS` counts as conclusive |
| Live-server 4D host tests (`test_manual_examples_live` and the other `*_live` methods) | written, **never run** (CI has no MySQL server) |
| Output-parameter write-back of real values (`&T`, `&8`, `&P`, `&O`) | only empty values exercised in a host; BLOB handle replacement: the SDK documentation says the old BLOB is disposed, while `4DPluginAPI.c` only replaces the handle, so check for a leak |
| `PICTURE TO BLOB` via `PA_ExecuteCommandByID(692)` for the PNG fallback; ownership of `PA_GetPictureData` descriptor strings | unverified in a host |
| Byte-identical extraction of each embedded format from a real 4D Picture; vector PDF/SVG import | unverified in a host |
| TLS in a host (bundled OpenSSL on macOS, Schannel on Windows) | not exercised (no server in CI); OpenSSL TLS proven only on Linux |
| MySQL 8.0 `caching_sha2_password`, current MySQL 8.4/9.x, current MariaDB LTS (11.4/11.8) | not tested (only MariaDB 10.11) |
| Windows Authenticode signing | **done since v0.1.2** (signer, digest and RFC 3161 timestamp verified). `v0.1.1` remains unsigned; do not redistribute it. |
| Native Intel macOS host; x86_64 4D | not done (CI ran arm64 only) |
| Gatekeeper/installation check by a user | not done beyond the pipeline's own DMG assessment |
| `actionlint` on the generated workflows | not run (the tool could not be installed in this session; the template marks it optional) |
| Counsel review of the static-linking relink offer | not done (see `docs/licensing.md`) |
