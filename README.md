[日本語](README.ja.md)

# 4D for MySQL

A modern native replacement for the historical **4D for MySQL** plugin
(2003/2004). It keeps the original command names, argument order, 4D types,
connection/select identifier model and zero-based field indexes, and talks
to current MySQL and MariaDB servers through
[MariaDB Connector/C](https://github.com/mariadb-corporation/mariadb-connector-c).

- Unicode end to end (UTF-16 at the 4D boundary, `utf8mb4` on the wire).
- Values are bound with server-side prepared statements; they are never
  pasted into SQL.
- Pictures are stored as one ordinary image file (PNG, PDF, SVG, TIFF, BMP,
  JPEG or GIF), never as a 4D container.
- No commands were added. The interface is the complete 28-command set of
  the 2004 reference guide, with its signatures: getters return their value
  through the last parameter, so existing code runs unchanged.

> **Status: [v0.1.2](https://github.com/miyako/4d-plugin-4D-for-MySQL/releases/tag/v0.1.2).**
> Built, signed and notarized on both platforms by the release pipeline: the
> macOS binary carries a Developer ID Application signature with the hardened
> runtime and a stapled notarization ticket, and the Windows `.4DX` carries an
> Authenticode signature with an RFC 3161 timestamp. It ran in tool4d 21.0 on
> macOS (arm64) and Windows (x64) without a database server.
> It has **not yet been tested inside 4D against a live MySQL or MariaDB
> server**; the database code is tested natively against MariaDB 10.11 on
> Linux. See [docs/validation.md](docs/validation.md) for exactly what is and
> is not established, and [docs/licensing.md](docs/licensing.md) for the
> bundled libraries.

## Requirements

- 4D 21 or later (test project `compatibilityVersion` 2101)
- macOS 11+ (universal: arm64 and x86_64) or Windows 10/11 x64
- MySQL or MariaDB server reachable over TCP

## Installation

1. Download `mysql-0.1.2.dmg` (macOS, notarized and stapled) or
   `mysql-0.1.2.zip` from the
   [release page](https://github.com/miyako/4d-plugin-4D-for-MySQL/releases/tag/v0.1.2),
   and check it against `SHA256SUMS`. The Windows `.4DX` inside the archive is
   Authenticode-signed, so `Get-AuthenticodeSignature` reports `Valid`.
2. Copy `mysql.bundle` into the `Plugins` folder of your 4D project
   (next to the `Project` folder), then restart 4D. The same bundle works on
   macOS and Windows.

The archive also contains the license notices of the bundled libraries
(`THIRD-PARTY-NOTICES/`, `THIRD-PARTY.json`) and the build provenance.

## Commands

Syntax as in the 2004 guide (String is Text in current 4D, Integer is Longint).

| Command | Syntax |
|---|---|
| `MySQL_Connect` | `MySQL_Connect(server; database; user; password) → Longint` |
| `MySQL_LastConnectFailure` | `MySQL_LastConnectFailure → String` |
| `MySQL_Close` | `MySQL_Close(connID)` |
| `MySQL_AddIntegerParameter` | `MySQL_AddIntegerParameter(connID; key; paramValue)` |
| `MySQL_AddLongintParameter` | `MySQL_AddLongintParameter(connID; key; paramValue)` |
| `MySQL_AddRealParameter` | `MySQL_AddRealParameter(connID; key; paramValue)` |
| `MySQL_AddStringParameter` | `MySQL_AddStringParameter(connID; key; paramValue)` |
| `MySQL_AddTextParameter` | `MySQL_AddTextParameter(connID; key; paramValue)` |
| `MySQL_AddDateParameter` | `MySQL_AddDateParameter(connID; key; paramValue)` |
| `MySQL_AddPictureParameter` | `MySQL_AddPictureParameter(connID; key; paramValue)` |
| `MySQL_AddBlobParameter` | `MySQL_AddBlobParameter(connID; key; paramValue)` |
| `MySQL_Select` | `MySQL_Select(connID; query) → Longint` |
| `MySQL_Execute` | `MySQL_Execute(connID; statement)` |
| `MySQL_ErrorCode` | `MySQL_ErrorCode(connID) → Longint` |
| `MySQL_ErrorString` | `MySQL_ErrorString(connID) → String` |
| `MySQL_FieldCount` | `MySQL_FieldCount(selectID) → Integer` |
| `MySQL_GetFieldName` | `MySQL_GetFieldName(selectID; fieldIndex; fieldName)` |
| `MySQL_NextRow` | `MySQL_NextRow(selectID) → Integer` (1 = row, 0 = end) |
| `MySQL_GetStringField` | `MySQL_GetStringField(selectID; fieldIndex; fieldValue)` |
| `MySQL_GetDateField` | `MySQL_GetDateField(selectID; fieldIndex; day; month; year)` |
| `MySQL_GetIntegerField` | `MySQL_GetIntegerField(selectID; fieldIndex; fieldValue)` |
| `MySQL_GetLongIntField` | `MySQL_GetLongIntField(selectID; fieldIndex; fieldValue)` |
| `MySQL_GetTextField` | `MySQL_GetTextField(selectID; fieldIndex; fieldValue)` |
| `MySQL_GetRealField` | `MySQL_GetRealField(selectID; fieldIndex; fieldValue)` |
| `MySQL_GetTimeField` | `MySQL_GetTimeField(selectID; fieldIndex; hour; minutes; seconds)` |
| `MySQL_GetPictureField` | `MySQL_GetPictureField(selectID; fieldIndex; fieldValue)` |
| `MySQL_GetBlobField` | `MySQL_GetBlobField(selectID; fieldIndex; fieldValue)` |
| `MySQL_CloseSelect` | `MySQL_CloseSelect(selectID)` |

Example:

```4d
var $conn; $sel; $id : Integer
var $name : Text
$conn:=MySQL_Connect("db.example.com:3306"; "shop"; "user"; "secret")
If ($conn=0)
	ALERT(MySQL_LastConnectFailure)
Else 
	MySQL_AddStringParameter($conn; "%1"; "O'Reilly")
	$sel:=MySQL_Select($conn; "SELECT id, name FROM customers WHERE name = %1")
	If ($sel=0)
		ALERT(MySQL_ErrorString($conn))
	Else 
		While (MySQL_NextRow($sel)=1)
			// field indexes are zero-based
			MySQL_GetLongIntField($sel; 0; $id)
			MySQL_GetStringField($sel; 1; $name)
		End while 
		MySQL_CloseSelect($sel)
	End if 
	MySQL_Close($conn)
End if 
```

Do not quote placeholders: write `name = %1`, not `name = '%1'`.

Behaviors that the 2004 guide leaves unspecified (parameter lifetime, SQL
NULL, overflow, time zones, TLS, picture format selection, error codes) are
listed in [docs/compatibility-matrix.md](docs/compatibility-matrix.md). In
short:

- Parameter registrations are consumed by the next `MySQL_Select` or
  `MySQL_Execute` on the connection.
- A getter that reads SQL NULL writes the empty value to its output and
  sets `MySQL_ErrorCode` to −5.
- Values outside the Integer or Longint range give 0 with error −7;
  they are never truncated silently.
- TLS is used when the server offers it (certificate not verified).
- Do not follow the guide's `OLD_PASSWORD()` note for 4.1/5.0 servers; current
  authentication methods are supported.

## Constants

None.

## Building from source

Prerequisites: CMake 3.20+, Perl and Make (macOS, for OpenSSL), Xcode
(macOS) or Visual Studio 2022+ (Windows). The first macOS configure
downloads the pinned OpenSSL 3.5.10 release (checked against its SHA-256)
and builds it for both architectures, which takes a few minutes; later
configures reuse it.

```bash
git clone --recurse-submodules https://github.com/miyako/4d-plugin-4D-for-MySQL.git
```

macOS:

```bash
cmake -S mysql -B mysql/build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
```

```bash
cmake --build mysql/build --config Release
```

Windows:

```bash
cmake -S mysql -B mysql/build -A x64
```

```bash
cmake --build mysql/build --config Release
```

MariaDB Connector/C, zlib and (on macOS) OpenSSL are linked statically, so
the plugin is one self-contained binary per platform. Windows uses Schannel
for TLS. To relink with a modified Connector/C, replace the
`mariadb-connector-c-src` submodule and rebuild; see
[docs/licensing.md](docs/licensing.md).

The plugin is written to `mysql/mysql-test/Plugins/`.

## Tests

Native tests (any platform, including Linux) of the SDK-independent core.
On Linux the system OpenSSL is used unless `-DMYSQL_BUNDLED_OPENSSL=ON`:

```bash
cmake -S mysql -B build/native
```

```bash
cmake --build build/native --target fdm_native_tests
```

```bash
FDM_TEST_SERVER=127.0.0.1 FDM_TEST_USER=fourd FDM_TEST_PASSWORD=secret FDM_TEST_DATABASE=fourd_test ./build/native/fdm_native_tests
```

Without `FDM_TEST_SERVER`, live tests are skipped.

4D host tests run with tool4d:

```bash
tool4d --dataless --startup-method=test_all --project=mysql/mysql-test/Project/mysql.4DProject
```

They print `PASS` on success. Copy
`mysql/mysql-test/Resources/mysql-test-server.example.json` to
`mysql-test-server.json` in the same folder to enable the live-server
methods.

## CI/CD

The workflows are generated from the pinned
[4d-plugin-template](https://github.com/miyako/4d-plugin-template)
(see [AGENTS.md](AGENTS.md)):

- **Build and Test** (`test.yml`): every push and pull request. Builds both
  platforms, runs the native tests and the tool4d tests, and checks the
  package layout.
- **Bump version** (`bump-version.yml`): commits a new `VERSION`.
- **Build** (`release.yml`): signs, notarizes, verifies and publishes
  `vVERSION` from the default branch.

## License

MIT for this repository. The plugin binaries also contain MariaDB
Connector/C (LGPL-2.1-or-later), zlib (Zlib) and, on macOS, OpenSSL
(Apache-2.0); see [THIRD-PARTY-NOTICES](THIRD-PARTY-NOTICES)
and [docs/licensing.md](docs/licensing.md).
