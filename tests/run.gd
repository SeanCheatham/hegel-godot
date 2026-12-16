extends SceneTree

const Runner := preload("res://addons/hegel/hegel_test_runner.gd")
const Properties := preload("res://tests/properties.gd")

func _initialize() -> void:
	_run.call_deferred()

func _run() -> void:
	var result := Hegel.run("expected_script_error", func(_context: HegelTestCase) -> void:
		var values: Array[int] = []
		var value: int = values[0]
		print(value)
	, {"test_cases": 1, "database": "disabled", "print_blob": false})
	if result.status != HegelResult.FAILED or not result.output.contains("Out of bounds"):
		quit(2)
		return
	print("PASS top-level script error capture")
	quit(await Runner.run(Properties.new()))
