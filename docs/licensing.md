# Licensing and distribution plan

This is an engineering compliance plan, **not legal advice**. Distribution
counsel must review the final Windows and macOS packages, the notices, the
library-replacement mechanism and any signing constraints before release.
Dynamic linking alone does not make a distribution LGPL-compliant.

## Components

| Component | Version / pin | License | How it reaches the binary |
|---|---|---|---|
| Plugin source (this repository) | — | MIT (`LICENSE`) | plugin binary |
| 4D Plugin SDK | `ad7944b` (submodule) | MIT | `4DPluginAPI.c` compiled into the plugin |
| MariaDB Connector/C | `v3.4.9`, commit `64e9fe0` (submodule) | LGPL-2.1-or-later | `libmariadb` (see linkage below) |
| zlib (bundled in Connector/C `external/zlib`) | 1.3.1 | Zlib | compiled into libmariadb (`WITH_EXTERNAL_ZLIB=OFF`) |
| ed25519 ref10 code (Connector/C `plugins/auth/ref10`) | as in v3.4.9 | no license file in the tree; upstream SUPERCOP ref10 is public domain | compiled into libmariadb (`client_ed25519`, `parsec`) — **audit item** |
| TLS backend | Windows: Schannel (OS). macOS: OpenSSL 3.x (not yet provisioned) | OS / Apache-2.0 | Windows: system DLLs. macOS: **open item**, see below |

Notices shipped: `THIRD-PARTY-NOTICES/mariadb-connector-c.txt` (full
LGPL-2.1 text from `COPYING.LIB`) and `THIRD-PARTY-NOTICES/zlib.txt`. An
OpenSSL notice must be added when OpenSSL is bundled.

### Connector/C build options

Set in `mysql/CMakeLists.txt` before `add_subdirectory`:

- No curl, no iconv, no dynamic columns, no unit tests, bundled zlib.
- Authentication plugins `caching_sha2_password`, `sha256_password`,
  `client_ed25519` and `parsec` are compiled **into** libmariadb
  (`STATIC`), so no separate client-plugin modules are shipped or loaded
  from a plugin directory.
- Not built: `dialog`, `mysql_clear_password`, `mysql_old_password`,
  `auth_gssapi_client`, `remote_io`, `replication`, `zstd`, named-pipe and
  shared-memory transports. Optional plugins with their own dependencies
  (GSSAPI, curl) are thereby excluded from the audit surface.

## Linkage: the conflict that needs an owner decision

The specification requires **dynamic** linking of Connector/C for the
initial release (a separate, user-replaceable library). The canonical
generated pipeline in `4d-plugin-template` (pinned at `283640d`) supports
only `dependencies: []` or its **static** third-party profile: its staging
checks reject a 4DX that imports any non-system DLL and a Mach-O that links
anything outside `/usr/lib` and `/System/Library` or carries `LC_RPATH`. A
dynamically linked plugin therefore cannot pass the generated **Build and
Test** or **Build** workflows as they are.

The CMake build supports both, through `MYSQL_CONNECTOR_LINKAGE`:

| | `SHARED` (default, matches the specification) | `STATIC` (matches the generated pipeline) |
|---|---|---|
| macOS | `Contents/Frameworks/libmariadb.3.dylib`, install name `@rpath/…`, plugin `LC_RPATH` `@loader_path/../Frameworks` | linked into the Mach-O |
| Windows | `Contents/Windows64/libmariadb.dll`, delay-loaded and preloaded by full path at `kInitPlugin` (the 4D executable's folder, not the plugin's, is searched for implicit imports) | linked into the 4DX; imports only system DLLs (`ws2_32`, `secur32`, `crypt32`, `bcrypt`, `shlwapi`) |
| LGPL relinking | user replaces the library file with a compatible build | users must be able to relink: publish this repository's source, the pinned build inputs and build instructions (the pipeline's `copyleft_acknowledged` profile records this) |
| Generated pipeline | **rejected** by staging | accepted with a `static` dependency profile |

Options, for the owner to choose:

1. **Keep SHARED** and extend the canonical template with a reviewed
   "bundled dynamic library" profile (architecture, dependency closure,
   install names, signing of the nested dylib, notarization). The template
   guide says new profiles need their own acceptance tests; this repository
   must not hand-edit generated workflows.
2. **Use STATIC** for the release and rely on source availability for LGPL
   relinking (this repository is public and MIT; Connector/C is pinned as a
   submodule). This contradicts specification §5 and needs explicit sign-off.

Until that decision, no workflows have been generated (see
`docs/validation.md`).

### Replacement test (SHARED)

Required before release: build a second libmariadb from the same tag with a
visible change (for example a modified `mysql_get_client_info` string),
swap it into the installed plugin, re-sign as required on macOS, and check
that the plugin loads and connects. On macOS, replacing a dylib inside a
signed, notarized bundle invalidates the bundle signature; document how
users re-sign (ad hoc) after replacement, and have counsel confirm that this
satisfies the relinking requirement.

## macOS OpenSSL (open item)

Connector/C 3.4 has no native macOS TLS backend. `caching_sha2_password`
full authentication (MySQL 8 default) needs TLS or RSA, both of which need
a crypto library. A pinned, universal (`arm64;x86_64`) OpenSSL 3.x built
from source is required; Homebrew or system copies are not acceptable.
OpenSSL 3 is Apache-2.0 (compatible with LGPL-2.1-or-later distribution);
add its notice. `MYSQL_TLS_BACKEND=OFF` builds without TLS but then cannot
authenticate new `caching_sha2_password` sessions over plaintext.

## Provenance to record for each release

Source SHA; SDK, template and Connector/C commits; toolchain versions;
`MYSQL_CONNECTOR_LINKAGE` and `MYSQL_TLS_BACKEND`; Connector/C CMake cache
options; linked library names (`otool -L`, PE import table); SHA-256 of every
shipped binary; OpenSSL version and build options (macOS).
