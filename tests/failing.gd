extends SceneTree

const Runner := preload("res://addons/hegel/hegel_test_runner.gd")

class FailingSuite:
	extends RefCounted
	func test_expected_failure(tc: HegelTestCase) -> void:
		tc.check(false, "Expected suite failure")

func _initialize() -> void:
	_run.call_deferred()

func _run() -> void:
	quit(await Runner.run(FailingSuite.new(), PackedStringArray(["--database=disabled", "--test-cases=1"])))
