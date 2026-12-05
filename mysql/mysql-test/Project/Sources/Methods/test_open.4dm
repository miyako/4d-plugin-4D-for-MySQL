//%attributes = {"invisible":true}
#DECLARE($config : Object) : Integer
var $conn : Integer
$conn:=MySQL_Connect(String($config.server); String($config.database); String($config.user); String($config.password))
ASSERT($conn#0; "MySQL_Connect failed: "+MySQL_LastConnectFailure)
return $conn
