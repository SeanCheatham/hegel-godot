extends SceneTree

const Runner := preload("res://addons/hegel/hegel_test_runner.gd")

func _initialize() -> void:
	_run.call_deferred()

func _run() -> void:
	quit(await Runner.run_script("res://examples/properties.gd"))
