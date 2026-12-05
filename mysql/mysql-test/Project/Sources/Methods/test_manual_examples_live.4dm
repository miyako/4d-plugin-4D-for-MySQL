//%attributes = {"invisible":true}
// The examples of the 2004 reference guide, run as written apart from typos
// (missing parentheses and quotes) and the array position: the guide inserts
// at Size of array, which would put each new element before the last one.
#DECLARE($config : Object)
var $connID; $selectID; $selID; $NewPos : Integer
$connID:=test_open($config)
MySQL_Execute($connID; "CREATE TEMPORARY TABLE clients (id_clt INT AUTO_INCREMENT PRIMARY KEY, name_clt VARCHAR(60), email_clt VARCHAR(80), country_clt VARCHAR(40), num INT, name VARCHAR(60), amount DOUBLE, comment TEXT, zip_code VARCHAR(10), good_one VARCHAR(3), last_order_date DATE)")
assert_ok($connID; "create clients")

// MySQL_Execute, example (2)
MySQL_AddIntegerParameter($connID; "%1"; 4578)
MySQL_AddStringParameter($connID; "%2"; "Boeing Corp")
MySQL_AddRealParameter($connID; "%3"; 95798.9)
MySQL_AddTextParameter($connID; "%4"; "It’s a test")
MySQL_Execute($connID; "INSERT INTO clients (num, name, amount, comment) VALUES (%1, %2, %3, %4)")
assert_ok($connID; "manual Execute example (2)")
MySQL_Execute($connID; "UPDATE clients SET name_clt = name, email_clt = 'info@example.com', zip_code = '90210', last_order_date = '2005-06-10'")
assert_ok($connID; "prepare rows")

// MySQL_Execute, example (1) and MySQL_ErrorCode
MySQL_Execute($connID; "UPDATE clients SET good_one='Yes' WHERE zip_code='90210'")
ASSERT(MySQL_ErrorCode($connID)=0; MySQL_ErrorString($connID))
assert_text(MySQL_ErrorString($connID); ""; "MySQL_ErrorString after success")

// MySQL_Select, example (2): a complete Select session
ARRAY LONGINT(arrLON_ClientID; 0)
ARRAY TEXT(arrSTR_Name; 0)
ARRAY TEXT(arrSTR_Email; 0)
var $id_clt : Integer
var $name_clt; $email_clt : Text
$selectID:=MySQL_Select($connID; "SELECT id_clt, name_clt, email_clt, country_clt FROM clients")
ASSERT($selectID#0; MySQL_ErrorString($connID))
While (0#MySQL_NextRow($selectID))
	$NewPos:=Size of array(arrLON_ClientID)+1
	MySQL_GetLongIntField($selectID; 0; $id_clt)
	INSERT IN ARRAY(arrLON_ClientID; $NewPos; 1)
	arrLON_ClientID{$NewPos}:=$id_clt
	MySQL_GetStringField($selectID; 1; $name_clt)
	INSERT IN ARRAY(arrSTR_Name; $NewPos; 1)
	arrSTR_Name{$NewPos}:=$name_clt
	MySQL_GetStringField($selectID; 2; $email_clt)
	INSERT IN ARRAY(arrSTR_Email; $NewPos; 1)
	arrSTR_Email{$NewPos}:=$email_clt
End while 
MySQL_CloseSelect($selectID)
ASSERT(Size of array(arrLON_ClientID)=1)
ASSERT(arrLON_ClientID{1}=1)
assert_text(arrSTR_Name{1}; "Boeing Corp"; "manual Select example name")
assert_text(arrSTR_Email{1}; "info@example.com"; "manual Select example email")

// MySQL_NextRow example
var $clientNum : Integer
var $clientName : Text
var $clientAmount : Real
$selID:=MySQL_Select($connID; "SELECT num, name, amount FROM clients WHERE last_order_date > '2005-05-31'")
ASSERT($selID#0; MySQL_ErrorString($connID))
While (0#MySQL_NextRow($selID))
	MySQL_GetIntegerField($selID; 0; $clientNum)
	MySQL_GetStringField($selID; 1; $clientName)
	MySQL_GetRealField($selID; 2; $clientAmount)
End while 
MySQL_CloseSelect($selID)
ASSERT($clientNum=4578)
assert_text($clientName; "Boeing Corp"; "manual NextRow example")
ASSERT($clientAmount=95798.9)

// MySQL_GetFieldName and MySQL_FieldCount
var $fieldName : Text
$selID:=MySQL_Select($connID; "SELECT num, name FROM clients")
ASSERT(MySQL_FieldCount($selID)=2)
MySQL_GetFieldName($selID; 1; $fieldName)
assert_text($fieldName; "name"; "MySQL_GetFieldName output")
MySQL_CloseSelect($selID)

// MySQL_Select, example (1), and the error path of example (2)
$selID:=MySQL_Select($connID; "SELECT * FROM clients WHERE zip_code = '90210'")
ASSERT($selID#0)
MySQL_CloseSelect($selID)
$selID:=MySQL_Select($connID; "SELECT * FROM no_such_table")
ASSERT($selID=0)
ASSERT(MySQL_ErrorCode($connID)=1146; "server error number")
ASSERT(MySQL_ErrorString($connID)#"")

MySQL_Close($connID)
