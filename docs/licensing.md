# Licensing and distribution plan

This is an engineering compliance plan, **not legal advice**. Distribution
counsel must review the final Windows and macOS packages, the notices, the
relinking offer and any signing constraints before release.

## Decision: static linking

The repository owner decided that the release links MariaDB Connector/C
**statically**. This replaces the specification's preference for a separate,
user-replaceable dynamic library (§5), which the canonical pipeline cannot
package: its staging accepts only one self-contained Mach-O and one 4DX that
load with operating-system libraries alone. The release uses the pipeline's
[static third-party dependency profile](../4d-plugin-template/docs/plugin-pipeline.md#static-third-party-dependency-profile),
configured in `.github/plugin-pipeline.json`.

The build has no other linkage mode: `mysql/CMakeLists.txt` links the static
`mariadbclient` target, and the shared `libmariadb` is never built.

## Components

| Component | Version / pin | License | Platforms | How it is obtained |
|---|---|---|---|---|
| Plugin source (this repository) | — | MIT (`LICENSE`) | both | — |
| 4D Plugin SDK | `ad7944b` (submodule) | MIT | both | `4DPluginAPI.c` compiled into the plugin |
| MariaDB Connector/C | `v3.4.9`, commit `64e9fe0` (submodule) | LGPL-2.1-or-later | both | built by `mysql/CMakeLists.txt` (`add_subdirectory`) |
| zlib | 1.3.1, bundled in Connector/C `external/zlib` | Zlib | both | compiled with Connector/C (`WITH_EXTERNAL_ZLIB=OFF`) |
| OpenSSL | 3.5.10 (LTS), official release tarball, SHA-256 `809c7302…56ca03` | Apache-2.0 | macOS | built at configure time by `mysql/cmake/BundledOpenSSL.cmake` |
| Schannel | Windows | OS | Windows | system DLLs (`secur32`, `crypt32`, `bcrypt`, `ncrypt`) |

The ed25519 "ref10" code in Connector/C (`plugins/auth/ref10`, used by
`client_ed25519` and `parsec`) carries no license file of its own; upstream
SUPERCOP distributes it as public domain. It is declared as part of the
Connector/C component and named in its notice. **Audit item** for counsel.

The pipeline configuration declares exactly these three components, with
`allowed_licenses` `Apache-2.0`, `LGPL-2.1-or-later`, `Zlib` and
`copyleft_acknowledged` `LGPL-2.1-or-later`. `THIRD-PARTY-NOTICES/` holds one
notice per component (`mariadb-connector-c.txt`, `openssl.txt`, `zlib.txt`);
the pipeline copies them into the package and writes `THIRD-PARTY.json`.

### Why OpenSSL is a tarball, not a submodule

The generated workflows check out submodules recursively. OpenSSL's own
submodules (test suites, fuzz corpora, Cloudflare quiche with a nested
BoringSSL) would be cloned on every run. The release tarball is pinned by
version and SHA-256 in `BundledOpenSSL.cmake`; CMake refuses any other bytes.
Building at configure time means Connector/C's `find_package(OpenSSL)` sees
real files, and the module fails if anything resolves outside its own
install prefix, so a system or Homebrew OpenSSL can never be linked.

OpenSSL options: `no-shared no-module no-dso no-engine no-legacy no-apps
no-tests no-docs no-zlib no-comp no-ui-console no-autoload-config`, one build
per architecture (`darwin64-arm64-cc`, `darwin64-x86_64-cc`) with
`-mmacosx-version-min` = the deployment target, merged with `lipo`. The
configure step checks that the generated headers are identical across
architectures. `OPENSSLDIR` points at a nonexistent path, and no
configuration file is loaded automatically.

### Connector/C build options

Set in `mysql/CMakeLists.txt` before `add_subdirectory`:

- No curl, no iconv, no dynamic columns, no unit tests, bundled zlib.
- Authentication plugins `caching_sha2_password`, `sha256_password`,
  `client_ed25519` and `parsec` are compiled into the client library, so
  nothing is loaded from a plugin directory at run time.
- Not built: `dialog`, `mysql_clear_password`, `mysql_old_password`,
  `auth_gssapi_client`, `remote_io`, `replication`, `zstd`.
- Windows: the named-pipe and shared-memory transports cannot be disabled in
  Connector/C 3.4.9, so they are compiled in statically; the plugin never
  uses them, because it forces TCP.
- Windows: static CRT (`/MT`) through `CMAKE_MSVC_RUNTIME_LIBRARY`, and
  `WIN32_LEAN_AND_MEAN`/`NOGDI` for Connector/C's sources. Built as a
  subproject, Connector/C skips its own MSVC setup, so the plugin's CMake
  supplies both.

## LGPL obligations with static linking

Static linking of an LGPL-2.1 library requires that users can relink the
plugin with a modified library (LGPL-2.1 §6). This release relies on
**source availability**:

- this repository is public under MIT and contains the complete plugin
  source, the CMake build and the generated pipeline;
- Connector/C is pinned as a submodule at an exact commit, and OpenSSL by
  version and hash;
- `README.md` documents the build. Replacing the `mariadb-connector-c-src`
  submodule with a modified Connector/C and rebuilding produces a relinked
  plugin.

Each release's `PROVENANCE.json` (written by the pipeline) binds the package
to the source commit, so users can find the exact inputs. Counsel should
confirm that this offer, together with the notice, satisfies §6, and
whether the offer must also appear in the release notes or the package.

On macOS, a user-relinked plugin is no longer covered by the Developer ID
signature; it must be re-signed (ad hoc is enough for local use). That does
not restrict relinking itself.

## Provenance to record for each release

Recorded by the pipeline (`PROVENANCE.json`, `THIRD-PARTY.json`): source SHA,
SDK commit, components, licenses, acknowledgments, static linkage and the
corresponding-source statement. Also note in the release record: Connector/C
commit, OpenSSL version and hash, `MYSQL_TLS_BACKEND` per platform, and the
toolchain versions from the run log.
