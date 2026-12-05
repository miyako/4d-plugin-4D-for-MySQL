//%attributes = {"invisible":true}
// Test helper: calls MySQL_GetFieldName in the manual's output-parameter form.
#DECLARE($selectID : Integer; $fieldIndex : Integer)->$value : Text
MySQL_GetFieldName($selectID; $fieldIndex; $value)
