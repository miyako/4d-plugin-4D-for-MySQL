//%attributes = {"invisible":true}
#DECLARE($conn : Integer; $label : Text)
ASSERT(MySQL_ErrorCode($conn)=0; $label+": "+String(MySQL_ErrorCode($conn))+" "+MySQL_ErrorString($conn))
