//%attributes = {"invisible":true}
// Test helper: calls MySQL_GetTextField in the manual's output-parameter form.
#DECLARE($selectID : Integer; $fieldIndex : Integer)->$value : Text
MySQL_GetTextField($selectID; $fieldIndex; $value)
