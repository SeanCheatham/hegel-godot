extends RefCounted

var scene_root: Node
var tree: SceneTree

func before_each(_tc: HegelTestCase) -> void:
	tree = Engine.get_main_loop() as SceneTree
	scene_root = Node.new()
	scene_root.name = "HegelScene"
	tree.root.add_child(scene_root)

func after_each(_tc: HegelTestCase) -> void:
	if is_instance_valid(scene_root) and not scene_root.is_queued_for_deletion():
		var parent := scene_root.get_parent()
		if parent:
			parent.remove_child(scene_root)
		scene_root.queue_free()
	await tree.process_frame

func add_node(node: Node) -> Node:
	scene_root.add_child(node)
	return node

func instantiate(scene: PackedScene) -> Node:
	return add_node(scene.instantiate())

func process_frames(count: int = 1) -> void:
	for _index in count:
		await tree.process_frame

func physics_frames(count: int = 1) -> void:
	for _index in count:
		await tree.physics_frame
