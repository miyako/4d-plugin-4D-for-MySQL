# Compatibility matrix

This plugin reproduces the public interface of *4D For MySQL Reference Guide*
(versions 2003/2004). Its goal is API and behavioral compatibility, not
binary compatibility. This page records, for every command, the 4D manifest
syntax used and every behavior that the 2004 manual does not specify.

"Decision" marks a behavior chosen for this implementation. None of them
was checked against the original plugin, because no executable of it was
available. Each one is a compatibility question to settle by experiment if
an old build turns up, not a claim about how the original behaved.

## Command count

The specification asked for "the original 26 commands", but its own tables
and the manual's command index list **28**. All 28 are implemented. No
commands, constants, Objects or Collections were added.

## Commands and manifest syntax

The selector is the 1-based position in `mysql/manifest.json`.

| # | Command | Manifest syntax | Notes |
|---|---|---|---|
| 1 | `MySQL_Connect` | `MySQL_Connect(&T;&T;&T;&T):L` | server; database; user; password → connID (0 on failure) |
| 2 | `MySQL_LastConnectFailure` | `MySQL_LastConnectFailure:T` | |
| 3 | `MySQL_Close` | `MySQL_Close(&L)` | |
| 4 | `MySQL_AddIntegerParameter` | `MySQL_AddIntegerParameter(&L;&T;&L)` | Integer range checked (see below) |
| 5 | `MySQL_AddLongintParameter` | `MySQL_AddLongintParameter(&L;&T;&L)` | |
| 6 | `MySQL_AddRealParameter` | `MySQL_AddRealParameter(&L;&T;&8)` | `&8`, not `&R` (template guide) |
| 7 | `MySQL_AddStringParameter` | `MySQL_AddStringParameter(&L;&T;&T)` | String is Text in modern 4D |
| 8 | `MySQL_AddTextParameter` | `MySQL_AddTextParameter(&L;&T;&T)` | |
| 9 | `MySQL_AddDateParameter` | `MySQL_AddDateParameter(&L;&T;&D)` | |
| 10 | `MySQL_AddPictureParameter` | `MySQL_AddPictureParameter(&L;&T;&P)` | |
| 11 | `MySQL_AddBlobParameter` | `MySQL_AddBlobParameter(&L;&T;&O)` | `&O` is BLOB |
| 12 | `MySQL_Select` | `MySQL_Select(&L;&T):L` | → selectID (0 on failure) |
| 13 | `MySQL_Execute` | `MySQL_Execute(&L;&T)` | no return value, as in the manual |
| 14 | `MySQL_ErrorCode` | `MySQL_ErrorCode(&L):L` | |
| 15 | `MySQL_ErrorString` | `MySQL_ErrorString(&L):T` | |
| 16 | `MySQL_FieldCount` | `MySQL_FieldCount(&L):L` | Integer return declared as Longint |
| 17 | `MySQL_GetFieldName` | `MySQL_GetFieldName(&L;&L):T` | zero-based index |
| 18 | `MySQL_NextRow` | `MySQL_NextRow(&L):L` | 1 = row, 0 = end |
| 19 | `MySQL_GetStringField` | `MySQL_GetStringField(&L;&L):T` | |
| 20 | `MySQL_GetDateField` | `MySQL_GetDateField(&L;&L;&L;&L;&L)` | day; month; year written back |
| 21 | `MySQL_GetIntegerField` | `MySQL_GetIntegerField(&L;&L):L` | |
| 22 | `MySQL_GetLongIntField` | `MySQL_GetLongIntField(&L;&L):L` | |
| 23 | `MySQL_GetTextField` | `MySQL_GetTextField(&L;&L):T` | |
| 24 | `MySQL_GetRealField` | `MySQL_GetRealField(&L;&L):8` | **Real return letter not host-verified** |
| 25 | `MySQL_GetTimeField` | `MySQL_GetTimeField(&L;&L;&L;&L;&L)` | hour; minutes; seconds written back |
| 26 | `MySQL_GetPictureField` | `MySQL_GetPictureField(&L;&L):P` | |
| 27 | `MySQL_GetBlobField` | `MySQL_GetBlobField(&L;&L):O` | |
| 28 | `MySQL_CloseSelect` | `MySQL_CloseSelect(&L)` | |

**Integer is declared as `&L`/`:L`.** In current 4D project databases an
Integer variable is a Longint, and the template guide does not verify `&I`
or an `:I` return. The 16-bit meaning of "Integer" is kept by range checks,
not by the token.

**Output parameters** (`MySQL_GetDateField`, `MySQL_GetTimeField`) are
declared `&L` and written with `PA_SetLongParameter`. The caller passes
variables, as in the manual (not pointers).

**Signature discrepancy in the specification.** §8.1 of the specification
writes `MySQL_GetPictureField(selectID; fieldIndex; fieldValue)`, while its
command table and the 2004 manual's own page show a function returning a
Picture. The function form is implemented.

## Connection

| Topic | Behavior |
|---|---|
| Server string | `host`, `host:port`, `[ipv6]`, `[ipv6]:port`, or a bare IPv6 literal (two or more colons, default port). Empty host → `localhost`. Port must be 1–65535; otherwise the connection fails with "Invalid port …". |
| Transport | Always TCP. `localhost` is never redirected to a Unix socket or named pipe, so the documented host/port behavior holds on every platform. |
| Character set | `utf8mb4` is negotiated for client, connection and results. |
| Timeouts | **Decision:** connect 15 s; read 300 s; write 300 s. The 2004 API has no way to change them. A query that sends no data for 300 s fails with a client error. |
| `LOAD DATA LOCAL INFILE` | Disabled. |
| Multiple statements | Not enabled (`CLIENT_MULTI_STATEMENTS` off): one statement per call. Extra result sets from `CALL` are drained after the first is stored. |
| TLS | **Decision, owner review needed:** "preferred". TLS is used when the server offers it, with no certificate verification; a server without TLS is reached in plaintext. Connector/C 3.4 otherwise *requires* TLS with a verified certificate, which refused the local test server ("SSL is required, but the server does not support it"). The original plugin had no TLS, and the 2004 API cannot carry a CA or a verification mode. This protects against passive eavesdropping but **not** against an active man-in-the-middle. |
| Authentication | `mysql_native_password`, `caching_sha2_password`, `sha256_password`, `client_ed25519` and `parsec` are compiled into libmariadb. `dialog`, cleartext, old-password, GSSAPI are not built. No `OLD_PASSWORD()` workaround. |
| `MySQL_LastConnectFailure` | **Decision:** kept per 4D process (`PA_GetCurrentProcessNumber`), cleared by a successful `MySQL_Connect` in that process, discarded when the process ends. It holds the connector's message (for example "Access denied for user …"). |

## Identifiers and lifecycle

| Topic | Behavior |
|---|---|
| ID allocation | One monotonic counter for connection and select IDs (1, 2, 3, …). IDs are never reused in a plugin session, and a connection ID is not a valid select ID. When the counter reaches 2³¹−1, new connects/selects fail instead of wrapping. |
| Scope | **Decision:** IDs are global to the 4D application, not per process. |
| Invalid IDs | Never crash. Commands return their empty value (0, "", empty BLOB/Picture, output parameters set to 0). |
| `MySQL_Close` | Closes the connection and every select it owns. Repeated or invalid close is a no-op. Pending parameter registrations are discarded. |
| `MySQL_CloseSelect` | Releases the stored result. Repeated or invalid close is a no-op. |
| Results | Each select stores its whole result on the client (`mysql_store_result` / `mysql_stmt_store_result`), so several selects can be open on one connection while other statements run. Memory use is the size of the result. |
| Plugin unload | `kDeinitPlugin` closes all selects and connections and calls `mysql_library_end`. |

## Parameters and placeholders

| Topic | Behavior |
|---|---|
| Binding | Values are never interpolated into SQL. Each key occurrence becomes `?` in a server-side prepared statement. Integer → `SMALLINT` binding, Longint → `INT`, Real → `DOUBLE`, String/Text → UTF-8 string, Date → `DATE`, Picture/BLOB → binary. Values over 1 MiB are streamed with `mysql_stmt_send_long_data`. |
| Statements without parameters | Use the text protocol (`mysql_real_query`), so statements that cannot be prepared still run. |
| Key matching | Keys are matched only in executable SQL: never inside `'…'`, `"…"`, `` `…` ``, `-- …`, `# …` or `/* … */` (including `/*! … */`). The longest key wins (`%10` before `%1`). A key that starts or ends with an identifier character must not touch another identifier character (`%1` does not match inside `%10`, `id` does not match inside `width`). Repeated keys bind the same value at each occurrence. |
| Unregistered placeholder | Left in the SQL unchanged; the server then reports it (typically error 1064), and `MySQL_Select` returns 0. |
| **Lifetime (decision)** | Re-registering a key replaces its value. All registrations are **consumed by the next `MySQL_Select` or `MySQL_Execute` on that connection**, whether it succeeds or fails, so they never accumulate. |
| Invalid registration | Empty key → error −11, nothing registered. Integer outside −32768..32767 → error −14, nothing registered. |
| Placeholder quoting | Callers must not quote placeholders (`WHERE name = %1`, not `'%1'`); a quoted key is a literal. This matches the manual, which says the plugin adds the quotes. |
| Date `00/00/00` | Bound as the zero date `0000-00-00`; servers in strict mode with `NO_ZERO_DATE` reject it. |

## Getters, NULL and conversion

Getters read the row made current by `MySQL_NextRow`; they never fetch.

| Topic | Behavior |
|---|---|
| **SQL NULL (decision)** | Every getter returns the type's empty value (0, "", 0/0/0, empty BLOB, empty Picture) **and sets `MySQL_ErrorCode` to −5**. An empty string or empty BLOB leaves the error at 0, so NULL and empty are distinguishable without new commands. |
| Before first row / after last | Error −4, empty value. |
| Field index | Zero-based; out of range → error −3. |
| String / Text | Both return the full value decoded from UTF-8 (invalid sequences → U+FFFD). String is **not** truncated to 255 characters. Returned text ends at the first U+0000, because `PA_ReturnString` takes a NUL-terminated buffer (SDK limitation). Binary columns are decoded as UTF-8 too; use `MySQL_GetBlobField` for bytes. |
| Integer | −32768..32767. Out of range → 0 and error −7. |
| Longint | 32-bit signed. Out of range (for example `INT UNSIGNED` above 2³¹−1, `BIGINT`) → 0 and error −7. |
| Decimal text to Integer/Longint | Truncated toward zero (`12.9` → 12), then range-checked. |
| Real | Nearest IEEE-754 double. `DECIMAL` beyond double precision is rounded, not an error. Beyond double range → error −7. |
| Non-numeric text | 0 and error −6. Parsing ignores the locale. |
| Date | From `DATE`, `DATETIME`, `TIMESTAMP`. Zero date → 0/0/0 with no error. `TIME` or other text → 0/0/0 and error −8. |
| Time | From `TIME` (hours up to 838), `DATETIME`, `TIMESTAMP`. Fractional seconds are truncated. **Decision:** a negative `TIME` gives all three outputs the sign (`-01:30:15` → −1, −30, −15). |
| Time zones | `TIMESTAMP` values are returned in the session time zone, which is the server's default; the plugin does not change `time_zone`. |
| BLOB | Exact bytes, including `00` and bytes above `7F`. No text conversion. |
| `BIT`, spatial and other binary types | Returned as raw bytes; numeric getters report −6. |

## Pictures

| Topic | Behavior |
|---|---|
| Database value | Exactly one ordinary image file. No prefix, envelope or 4D container. |
| Input selection | Representations listed by `PA_GetPictureData(picture, i, NULL)` are matched by extension, MIME type or UTI, and the first available by **PNG > PDF > SVG > TIFF > BMP > JPEG > GIF** is stored as extracted, without transcoding. |
| Fallback | Only when none of the seven is present (for example EMF only): `PICTURE TO BLOB(picture; blob; ".png")` through `PA_ExecuteCommandByID(692, …)`. The result must validate as PNG. |
| Extraction failure | A listed format whose bytes cannot be extracted, or do not validate as that format, is error −10. It is never replaced by the PNG fallback. An empty picture is error −10 and nothing is registered. |
| Output | Format detected by signature, then structurally checked (PNG IHDR/IEND, PDF `%%EOF`, TIFF IFD and strip/tile extents, BMP declared size, JPEG EOI, GIF trailer, SVG root/closing tag). Then `PA_CreatePicture`. Empty, malformed or unknown data → empty Picture and error −9. NULL → error −5. |
| Vector formats | PDF and SVG bytes are handed to 4D unchanged; whether 4D keeps them as vectors depends on the host (PDF pictures on Windows in particular are not qualified). |

## Error codes

Server and Connector/C errors keep their own numbers (1000+ server,
2000–2999 client). Plugin errors are negative:

| Code | Meaning |
|---|---|
| 0 | Last operation on the connection succeeded |
| −1 | Invalid connection ID (returned by `MySQL_ErrorCode` itself) |
| −3 | Field index out of range |
| −4 | No current row |
| −5 | Field value is SQL NULL (informational; empty value returned) |
| −6 | Value is not a number |
| −7 | Numeric overflow |
| −8 | Value is not a date/time of the requested kind |
| −9 | Stored bytes are not a supported, well-formed image |
| −10 | 4D Picture could not be encoded as an image file |
| −11 | Empty parameter key |
| −12 | Value larger than the SDK can transfer (2 GiB − 1) |
| −13 | Internal error |
| −14 | Integer parameter out of range |

**Clearing rule:** every command that names a valid connection, or a select
of a valid connection, clears that connection's error first.
`MySQL_ErrorCode` and `MySQL_ErrorString` only read it. Errors on one
connection never change another's.

## Threading

All commands are declared `threadSafe: false`. A global mutex guards the
registries, but that does not make blocking network calls safe in
preemptive processes, and the SDK interactions have not been audited for
it.

## Open compatibility questions

These need the original plugin (or its users) to settle:

1. Lifetime of parameter registrations (consumed vs. retained).
2. Whether placeholders inside quoted strings were substituted.
3. How the original exposed SQL NULL through each getter.
4. Whether IDs were global or per process, and whether they were reused.
5. String truncation at 255 characters in `MySQL_GetStringField`.
6. Original Picture storage format (likely PICT or a 4D container in 2004;
   intentionally not reproduced).
7. Behavior of `MySQL_Select` on statements without a result set.
