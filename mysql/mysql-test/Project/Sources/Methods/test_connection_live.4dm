//%attributes = {"invisible":true}
#DECLARE($config : Object)
var $conn; $sel; $bad : Integer
$conn:=test_open($config)
assert_text(MySQL_LastConnectFailure; ""; "no failure after success")

// The session negotiates utf8mb4.
$sel:=MySQL_Select($conn; "SELECT @@character_set_client, @@character_set_results")
ASSERT(MySQL_NextRow($sel)=1)
assert_text(MySQL_GetStringField($sel; 0); "utf8mb4"; "character_set_client")
assert_text(MySQL_GetStringField($sel; 1); "utf8mb4"; "character_set_results")
MySQL_CloseSelect($sel)
MySQL_Close($conn)

// Wrong password: 0 and the server's reason.
$bad:=MySQL_Connect(String($config.server); String($config.database); String($config.user); "wrong-"+String($config.password))
ASSERT($bad=0)
ASSERT(Position("Access denied"; MySQL_LastConnectFailure)>0; MySQL_LastConnectFailure)
