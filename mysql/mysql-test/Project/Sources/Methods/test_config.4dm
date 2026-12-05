//%attributes = {"invisible":true}
// Returns the live-server configuration, or Null when live tests are disabled.
#DECLARE() : Object
var $file : 4D.File
$file:=Folder(fk resources folder).file("mysql-test-server.json")
If ($file.exists)
	return JSON Parse($file.getText())
End if 
return Null
