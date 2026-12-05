//%attributes = {"invisible":true}
// Runs without a server: invalid identifiers must be harmless and every
// command must return its documented empty value.
var $bad : Integer
$bad:=987654321

// Connection-ID commands
ASSERT(MySQL_ErrorCode($bad)=-1)
assert_text(MySQL_ErrorString($bad); "Invalid connection ID"; "MySQL_ErrorString")
ASSERT(MySQL_Select($bad; "SELECT 1")=0)
MySQL_Execute($bad; "DO 1")
MySQL_AddIntegerParameter($bad; "%1"; 1)
MySQL_AddLongintParameter($bad; "%1"; 1)
MySQL_AddRealParameter($bad; "%1"; 1.5)
MySQL_AddStringParameter($bad; "%1"; "a")
MySQL_AddTextParameter($bad; "%1"; "a")
MySQL_AddDateParameter($bad; "%1"; !2020-01-01!)
var $pic : Picture
MySQL_AddPictureParameter($bad; "%1"; $pic)
var $blob : Blob
MySQL_AddBlobParameter($bad; "%1"; $blob)
MySQL_Close($bad)
MySQL_Close($bad)
ASSERT(MySQL_ErrorCode($bad)=-1)

// Select-ID commands
ASSERT(MySQL_FieldCount($bad)=0)
assert_text(MySQL_GetFieldName($bad; 0); ""; "MySQL_GetFieldName")
ASSERT(MySQL_NextRow($bad)=0)
assert_text(MySQL_GetStringField($bad; 0); ""; "MySQL_GetStringField")
assert_text(MySQL_GetTextField($bad; 0); ""; "MySQL_GetTextField")
ASSERT(MySQL_GetIntegerField($bad; 0)=0)
ASSERT(MySQL_GetLongIntField($bad; 0)=0)
ASSERT(MySQL_GetRealField($bad; 0)=0)
var $d; $m; $y; $h; $min; $s : Integer
$d:=9
$m:=9
$y:=9
MySQL_GetDateField($bad; 0; $d; $m; $y)
ASSERT(($d=0) & ($m=0) & ($y=0); "MySQL_GetDateField outputs")
$h:=9
$min:=9
$s:=9
MySQL_GetTimeField($bad; 0; $h; $min; $s)
ASSERT(($h=0) & ($min=0) & ($s=0); "MySQL_GetTimeField outputs")
$pic:=MySQL_GetPictureField($bad; 0)
ASSERT(Picture size($pic)=0)
$blob:=MySQL_GetBlobField($bad; 0)
ASSERT(BLOB size($blob)=0)
MySQL_CloseSelect($bad)
MySQL_CloseSelect($bad)

// Connection failures return 0 and explain why
var $conn : Integer
$conn:=MySQL_Connect("127.0.0.1:abc"; ""; ""; "")
ASSERT($conn=0)
ASSERT(Position("Invalid port"; MySQL_LastConnectFailure)>0; MySQL_LastConnectFailure)
$conn:=MySQL_Connect("127.0.0.1:1"; ""; "nobody"; "nothing")
ASSERT($conn=0)
ASSERT(MySQL_LastConnectFailure#""; "empty connect failure")
