//%attributes = {"invisible":true}
// Test helper: calls MySQL_GetLongIntField in the manual's output-parameter form.
#DECLARE($selectID : Integer; $fieldIndex : Integer)->$value : Integer
MySQL_GetLongIntField($selectID; $fieldIndex; $value)
