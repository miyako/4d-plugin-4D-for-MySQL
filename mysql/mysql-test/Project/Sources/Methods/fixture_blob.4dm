//%attributes = {"invisible":true}
#DECLARE($name : Text) : Blob
var $blob : Blob
DOCUMENT TO BLOB(Folder(fk resources folder).folder("fixtures").file($name).platformPath; $blob)
ASSERT(BLOB size($blob)>0; "missing fixture "+$name)
return $blob
