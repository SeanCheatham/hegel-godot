extends SceneTree

const Runner := preload("res://addons/hegel/hegel_test_runner.gd")
const Properties := preload("res://examples/properties.gd")

func _initialize() -> void:
	quit(Runner.run(Properties.new()))
