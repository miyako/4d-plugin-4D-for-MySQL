//%attributes = {"invisible":true}
#DECLARE($config : Object)
var $conn; $sel; $i : Integer
var $long : Text
var $values : Collection
$conn:=test_open($config)
MySQL_Execute($conn; "DROP TABLE IF EXISTS `表4d`")
MySQL_Execute($conn; "CREATE TABLE `表4d` (id INT, `名前` LONGTEXT) CHARACTER SET utf8mb4 COLLATE utf8mb4_bin")
assert_ok($conn; "Unicode table")
$long:=""
For ($i; 1; 20000)
	$long:=$long+"日本語😀𠮷"
End for 
$values:=[""; "日本語"; "カタカナ ｶﾀｶﾅ"; "😀👍🏽"; "𠮷野家"; "e"+Char(0x0301); $long]
For ($i; 0; $values.length-1)
	MySQL_AddLongintParameter($conn; "%1"; $i)
	MySQL_AddTextParameter($conn; "%2"; $values[$i])
	MySQL_Execute($conn; "INSERT INTO `表4d` VALUES (%1, %2)")
	assert_ok($conn; "Unicode insert "+String($i))
End for 
$sel:=MySQL_Select($conn; "SELECT `名前` FROM `表4d` ORDER BY id")
assert_text(MySQL_GetFieldName($sel; 0); "名前"; "Unicode column name")
For ($i; 0; $values.length-1)
	ASSERT(MySQL_NextRow($sel)=1)
	assert_text(MySQL_GetTextField($sel; 0); $values[$i]; "Unicode value "+String($i))
End for 
MySQL_CloseSelect($sel)
MySQL_Execute($conn; "DROP TABLE `表4d`")
MySQL_Close($conn)
