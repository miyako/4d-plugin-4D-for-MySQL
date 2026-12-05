//%attributes = {"invisible":true}
#DECLARE($config : Object)
var $conn; $sel; $i : Integer
var $file : Blob
var $pic; $empty : Picture
var $stored : Blob
var $files; $codecs : Collection
ARRAY TEXT($formats; 0)
$conn:=test_open($config)
MySQL_Execute($conn; "DROP TABLE IF EXISTS t4d_pic")
MySQL_Execute($conn; "CREATE TABLE t4d_pic (id INT, img LONGBLOB)")

$files:=["sample.png"; "sample.pdf"; "sample.svg"; "sample.tif"; "sample.bmp"; "sample.jpg"; "sample.gif"]
$codecs:=[".png"; ".pdf"; ".svg"; ".tif"; ".bmp"; ".jpg"; ".gif"]
For ($i; 0; $files.length-1)
	$file:=fixture_blob($files[$i])
	BLOB TO PICTURE($file; $pic)
	ASSERT(Picture size($pic)>0; "4D could not open "+$files[$i])
	MySQL_AddLongintParameter($conn; "%1"; $i)
	MySQL_AddPictureParameter($conn; "%2"; $pic)
	assert_ok($conn; "MySQL_AddPictureParameter "+$files[$i])
	MySQL_Execute($conn; "INSERT INTO t4d_pic VALUES (%1, %2)")
	assert_ok($conn; "INSERT "+$files[$i])
End for 

$sel:=MySQL_Select($conn; "SELECT img FROM t4d_pic ORDER BY id")
For ($i; 0; $files.length-1)
	ASSERT(MySQL_NextRow($sel)=1)
	// The database holds exactly the original file, byte for byte.
	$stored:=MySQL_GetBlobField($sel; 0)
	$file:=fixture_blob($files[$i])
	ASSERT(Generate digest($stored; SHA256 digest)=Generate digest($file; SHA256 digest); "stored bytes differ for "+$files[$i])
	$pic:=MySQL_GetPictureField($sel; 0)
	ASSERT(Picture size($pic)>0; "MySQL_GetPictureField "+$files[$i]+": "+MySQL_ErrorString($conn))
	GET PICTURE FORMATS($pic; $formats)
	ASSERT(Find in array($formats; $codecs[$i])>0; $files[$i]+" imported as "+$codecs[$i])
End for 
MySQL_CloseSelect($sel)

// Empty picture parameter is an extraction error, not an empty image.
MySQL_AddPictureParameter($conn; "%1"; $empty)
ASSERT(MySQL_ErrorCode($conn)=-10)

// Malformed, empty and NULL values are not pictures.
MySQL_Execute($conn; "INSERT INTO t4d_pic VALUES (100, 'not an image'), (101, ''), (102, NULL)")
$sel:=MySQL_Select($conn; "SELECT img FROM t4d_pic WHERE id >= 100 ORDER BY id")
ASSERT(MySQL_NextRow($sel)=1)
$pic:=MySQL_GetPictureField($sel; 0)
ASSERT((Picture size($pic)=0) & (MySQL_ErrorCode($conn)=-9); "malformed")
ASSERT(MySQL_NextRow($sel)=1)
$pic:=MySQL_GetPictureField($sel; 0)
ASSERT((Picture size($pic)=0) & (MySQL_ErrorCode($conn)=-9); "empty")
ASSERT(MySQL_NextRow($sel)=1)
$pic:=MySQL_GetPictureField($sel; 0)
ASSERT((Picture size($pic)=0) & (MySQL_ErrorCode($conn)=-5); "NULL")
MySQL_CloseSelect($sel)
MySQL_Execute($conn; "DROP TABLE t4d_pic")
MySQL_Close($conn)
