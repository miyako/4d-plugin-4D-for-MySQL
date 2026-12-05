//%attributes = {"invisible":true}
If (Application info.headless)
	
	test_offline
	
	var $config : Object
	$config:=test_config
	If ($config#Null)
		test_connection_live($config)
		test_parameters_live($config)
		test_select_execute_live($config)
		test_manual_examples_live($config)
		test_errors_live($config)
		test_getters_live($config)
		test_datetime_live($config)
		test_blob_live($config)
		test_picture_live($config)
		test_unicode_live($config)
		test_lifecycle_live($config)
	Else 
		LOG EVENT(Into system standard outputs; "live MySQL tests skipped: no Resources/mysql-test-server.json"+Char(Line feed); Information message)
	End if 
	
	LOG EVENT(Into system standard outputs; "PASS"+Char(Line feed); Information message)
	
End if 
