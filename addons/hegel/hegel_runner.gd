extends SceneTree

const Runner := preload("res://addons/hegel/hegel_test_runner.gd")

func _initialize() -> void:
	_run.call_deferred()

func _run() -> void:
	var suite_paths: Array[String] = []
	var arguments := PackedStringArray()
	for argument in OS.get_cmdline_user_args():
		if argument.begins_with("--"):
			arguments.append(argument)
		else:
			suite_paths.append(argument)
	if suite_paths.is_empty() and not arguments.has("--help"):
		push_error("Usage: godot --headless --path . --script res://addons/hegel/hegel_runner.gd -- SUITE [SUITE ...] [OPTIONS]")
		quit(2)
		return
	quit(await Runner.run_suites(suite_paths, arguments))
