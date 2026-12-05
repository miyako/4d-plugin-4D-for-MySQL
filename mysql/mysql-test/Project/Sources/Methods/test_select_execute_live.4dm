//%attributes = {"invisible":true}
#DECLARE($config : Object)
var $conn; $sel; $rows : Integer
$conn:=test_open($config)

// Zero rows
$sel:=MySQL_Select($conn; "SELECT 1 AS a FROM DUAL WHERE 1 = 0")
ASSERT($sel#0)
ASSERT(MySQL_FieldCount($sel)=1)
assert_text(MySQL_GetFieldName($sel; 0); "a"; "field name")
ASSERT(MySQL_NextRow($sel)=0)
MySQL_CloseSelect($sel)

// Many rows, multiple columns, zero-based field indexes
$sel:=MySQL_Select($conn; "WITH RECURSIVE r(n) AS (SELECT 1 UNION ALL SELECT n + 1 FROM r WHERE n < 500) SELECT n, CONCAT('row', n) AS label FROM r")
ASSERT($sel#0; MySQL_ErrorString($conn))
ASSERT(MySQL_FieldCount($sel)=2)
assert_text(MySQL_GetFieldName($sel; 1); "label"; "second field name")
$rows:=0
While (MySQL_NextRow($sel)=1)
	$rows:=$rows+1
	If ($rows=500)
		assert_text(MySQL_GetTextField($sel; 1); "row500"; "last row")
	End if 
End while 
ASSERT($rows=500)
ASSERT(MySQL_NextRow($sel)=0)
MySQL_CloseSelect($sel)

// Execute does not return a cursor; a statement without a result set
// through MySQL_Select yields zero fields.
MySQL_Execute($conn; "DO 1")
assert_ok($conn; "MySQL_Execute")
$sel:=MySQL_Select($conn; "DO 1")
ASSERT($sel#0)
ASSERT(MySQL_FieldCount($sel)=0)
ASSERT(MySQL_NextRow($sel)=0)
MySQL_CloseSelect($sel)
MySQL_Close($conn)
