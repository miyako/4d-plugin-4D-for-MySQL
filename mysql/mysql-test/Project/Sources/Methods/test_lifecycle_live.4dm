//%attributes = {"invisible":true}
#DECLARE($config : Object)
var $conn; $s1; $s2; $conn2 : Integer
$conn:=test_open($config)
$s1:=MySQL_Select($conn; "SELECT 1")
$s2:=MySQL_Select($conn; "SELECT 2")
ASSERT(($s1#0) & ($s2#0) & ($s1#$s2) & ($s1#$conn))
// Two cursors interleaved with a statement on the same connection.
ASSERT(MySQL_NextRow($s1)=1)
MySQL_Execute($conn; "DO 1")
ASSERT(MySQL_NextRow($s2)=1)
ASSERT(MySQL_GetLongIntField($s1; 0)=1)
ASSERT(MySQL_GetLongIntField($s2; 0)=2)

// Closing the connection invalidates its selects.
MySQL_Close($conn)
ASSERT(MySQL_NextRow($s1)=0)
ASSERT(MySQL_FieldCount($s2)=0)
MySQL_CloseSelect($s1)
MySQL_Close($conn)
ASSERT(MySQL_ErrorCode($conn)=-1)

// Identifiers are not reused, and a connection ID is not a select ID.
$conn2:=test_open($config)
ASSERT($conn2>$s2)
ASSERT(MySQL_FieldCount($conn2)=0)
MySQL_Close($conn2)
