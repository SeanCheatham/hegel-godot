extends RefCounted

func test_expected_failure(tc: HegelTestCase) -> void:
	tc.check(false, "Expected suite failure")
