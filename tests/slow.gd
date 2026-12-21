extends RefCounted

func hegel_options() -> Dictionary:
	return {"test_cases": 1, "database": "disabled", "print_blob": false}

func test_slow(_tc: HegelTestCase) -> void:
	OS.delay_msec(200)
