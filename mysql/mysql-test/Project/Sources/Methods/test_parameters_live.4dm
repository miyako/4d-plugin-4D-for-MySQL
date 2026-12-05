//%attributes = {"invisible":true}
#DECLARE($config : Object)
var $conn; $sel : Integer
$conn:=test_open($config)
MySQL_Execute($conn; "DROP TABLE IF EXISTS t4d_params")
MySQL_Execute($conn; "CREATE TABLE t4d_params (i SMALLINT, l INT, r DOUBLE, s VARCHAR(255), t LONGTEXT, d DATE, b LONGBLOB) CHARACTER SET utf8mb4")
assert_ok($conn; "CREATE TABLE")

var $blob : Blob
SET BLOB SIZE($blob; 4)
$blob{0}:=0
$blob{1}:=127
$blob{2}:=128
$blob{3}:=255
var $string; $text : Text
$string:="O'Reilly \\ \"x\" 日本語"
$text:="😀 𠮷 e"+Char(0x0301)

MySQL_AddIntegerParameter($conn; "%1"; -32768)
MySQL_AddLongintParameter($conn; "%2"; 2147483647)
MySQL_AddRealParameter($conn; "%3"; -1234.5625)
MySQL_AddStringParameter($conn; "%4"; $string)
MySQL_AddTextParameter($conn; "%5"; $text)
MySQL_AddDateParameter($conn; "%6"; !2024-02-29!)
MySQL_AddBlobParameter($conn; "%7"; $blob)
MySQL_Execute($conn; "INSERT INTO t4d_params VALUES (%1, %2, %3, %4, %5, %6, %7)")
assert_ok($conn; "INSERT with eight-type parameters")

$sel:=MySQL_Select($conn; "SELECT i, l, r, s, t, d, b FROM t4d_params")
ASSERT($sel#0)
ASSERT(MySQL_NextRow($sel)=1)
ASSERT(MySQL_GetIntegerField($sel; 0)=-32768)
ASSERT(MySQL_GetLongIntField($sel; 1)=2147483647)
ASSERT(MySQL_GetRealField($sel; 2)=-1234.5625)
assert_text(MySQL_GetStringField($sel; 3); $string; "String parameter")
assert_text(MySQL_GetTextField($sel; 4); $text; "Text parameter")
var $d; $m; $y : Integer
MySQL_GetDateField($sel; 5; $d; $m; $y)
ASSERT(($d=29) & ($m=2) & ($y=2024); "Date parameter")
var $out : Blob
$out:=MySQL_GetBlobField($sel; 6)
ASSERT(BLOB size($out)=4)
ASSERT(($out{0}=0) & ($out{1}=127) & ($out{2}=128) & ($out{3}=255); "BLOB parameter bytes")
ASSERT(MySQL_NextRow($sel)=0)
MySQL_CloseSelect($sel)

// Repeated key, placeholders in literals/comments, SQL-looking value.
MySQL_AddTextParameter($conn; "%1"; "x' OR '1'='1")
$sel:=MySQL_Select($conn; "SELECT %1 = %1, '%1', %1 /* %1 */")
ASSERT(MySQL_NextRow($sel)=1)
ASSERT(MySQL_GetLongIntField($sel; 0)=1)
assert_text(MySQL_GetTextField($sel; 1); "%1"; "placeholder inside literal")
assert_text(MySQL_GetTextField($sel; 2); "x' OR '1'='1"; "SQL-looking value")
MySQL_CloseSelect($sel)

// Re-registering a key replaces it; registrations are consumed.
MySQL_AddLongintParameter($conn; "%1"; 1)
MySQL_AddLongintParameter($conn; "%1"; 2)
$sel:=MySQL_Select($conn; "SELECT %1")
ASSERT(MySQL_NextRow($sel)=1)
ASSERT(MySQL_GetLongIntField($sel; 0)=2)
MySQL_CloseSelect($sel)
$sel:=MySQL_Select($conn; "SELECT %1")
ASSERT($sel=0; "registration was not consumed")
ASSERT(MySQL_ErrorCode($conn)>0)

// Invalid registrations.
MySQL_AddLongintParameter($conn; ""; 1)
ASSERT(MySQL_ErrorCode($conn)=-11)
MySQL_AddIntegerParameter($conn; "%1"; 40000)
ASSERT(MySQL_ErrorCode($conn)=-14)

MySQL_Execute($conn; "DROP TABLE t4d_params")
MySQL_Close($conn)
