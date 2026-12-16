extends RefCounted

func hegel_options() -> Dictionary:
	return {"test_cases": 10, "database": "disabled", "print_blob": false}

func expected_failure(body: Callable) -> HegelResult:
	return Hegel.run("expected_failure", body, {"test_cases": 1, "database": "disabled", "print_blob": false})

func test_assertion_helpers(tc: HegelTestCase) -> void:
	tc.check_true(true)
	tc.check_false(false)
	tc.check_equal(2 + 2, 4)
	tc.check_not_equal(2, 3)

func test_check_failure_is_captured(tc: HegelTestCase) -> void:
	var result := expected_failure(func(context: HegelTestCase) -> void:
		context.check_equal(1, 2)
	)
	tc.check_equal(result.status, HegelResult.FAILED)
	tc.check_true(result.output.contains("Expected 2, got 1"), result.output)

func test_returned_false_is_captured(tc: HegelTestCase) -> void:
	var result := expected_failure(func(_context: HegelTestCase) -> bool:
		return false
	)
	tc.check_equal(result.status, HegelResult.FAILED)
	tc.check_true(result.output.contains("Property returned false"), result.output)

func test_godot_assert_is_captured(tc: HegelTestCase) -> void:
	var result := expected_failure(func(_context: HegelTestCase) -> void:
		assert(false, "Expected assertion")
	)
	tc.check_equal(result.status, HegelResult.FAILED)
	tc.check_true(result.output.contains("Expected assertion"), result.output)
