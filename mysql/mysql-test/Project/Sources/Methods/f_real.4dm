//%attributes = {"invisible":true}
// Test helper: calls MySQL_GetRealField in the manual's output-parameter form.
#DECLARE($selectID : Integer; $fieldIndex : Integer)->$value : Real
MySQL_GetRealField($selectID; $fieldIndex; $value)
