//%attributes = {"invisible":true}
// Test helper: calls MySQL_GetBlobField in the manual's output-parameter form.
#DECLARE($selectID : Integer; $fieldIndex : Integer)->$value : Blob
MySQL_GetBlobField($selectID; $fieldIndex; $value)
