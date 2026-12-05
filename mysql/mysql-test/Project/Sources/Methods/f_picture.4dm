//%attributes = {"invisible":true}
// Test helper: calls MySQL_GetPictureField in the manual's output-parameter form.
#DECLARE($selectID : Integer; $fieldIndex : Integer)->$value : Picture
MySQL_GetPictureField($selectID; $fieldIndex; $value)
