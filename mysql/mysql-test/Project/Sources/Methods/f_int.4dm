//%attributes = {"invisible":true}
// Test helper: calls MySQL_GetIntegerField in the manual's output-parameter form.
#DECLARE($selectID : Integer; $fieldIndex : Integer)->$value : Integer
MySQL_GetIntegerField($selectID; $fieldIndex; $value)
