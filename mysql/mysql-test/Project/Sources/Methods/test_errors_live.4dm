//%attributes = {"invisible":true}
#DECLARE($config : Object)
var $a; $b; $sel : Integer
var $ignored : Text
$a:=test_open($config)
$b:=test_open($config)

MySQL_Execute($a; "SELECT * FROM no_such_table_4d")
ASSERT(MySQL_ErrorCode($a)=1146)
ASSERT(Position("no_such_table_4d"; MySQL_ErrorString($a))>0)
ASSERT(MySQL_ErrorCode($b)=0; "error leaked to another connection")
MySQL_Execute($b; "BROKEN SQL")
ASSERT(MySQL_ErrorCode($b)=1064)
ASSERT(MySQL_ErrorCode($a)=1146; "reading or another failure changed the error")

// A successful operation clears the error.
$sel:=MySQL_Select($a; "SELECT NULL, 'abc', 70000, ''")
ASSERT(MySQL_ErrorCode($a)=0)
assert_text(MySQL_ErrorString($a); ""; "cleared error string")

// Getter errors are reported on the select's connection.
$ignored:=MySQL_GetTextField($sel; 0)
ASSERT(MySQL_ErrorCode($a)=-4; "no current row")
ASSERT(MySQL_NextRow($sel)=1)
assert_text(MySQL_GetTextField($sel; 0); ""; "NULL as text")
ASSERT(MySQL_ErrorCode($a)=-5; "NULL is reported")
assert_text(MySQL_GetTextField($sel; 3); ""; "empty string")
ASSERT(MySQL_ErrorCode($a)=0; "empty string is not NULL")
ASSERT(MySQL_GetLongIntField($sel; 1)=0)
ASSERT(MySQL_ErrorCode($a)=-6; "not a number")
ASSERT(MySQL_GetIntegerField($sel; 2)=0)
ASSERT(MySQL_ErrorCode($a)=-7; "Integer overflow")
ASSERT(MySQL_GetLongIntField($sel; 2)=70000)
$ignored:=MySQL_GetFieldName($sel; 4)
ASSERT(MySQL_ErrorCode($a)=-3; "field index out of range")
$ignored:=MySQL_GetFieldName($sel; -1)
ASSERT(MySQL_ErrorCode($a)=-3)
MySQL_CloseSelect($sel)

// Japanese text in a server error message.
MySQL_Execute($a; "SELECT * FROM 存在しない表")
ASSERT(Position("存在しない表"; MySQL_ErrorString($a))>0; MySQL_ErrorString($a))

MySQL_Close($a)
MySQL_Close($b)
