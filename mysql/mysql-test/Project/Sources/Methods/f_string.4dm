//%attributes = {"invisible":true}
// Test helper: calls MySQL_GetStringField in the manual's output-parameter form.
#DECLARE($selectID : Integer; $fieldIndex : Integer)->$value : Text
MySQL_GetStringField($selectID; $fieldIndex; $value)
