extends "res://addons/hegel/hegel_scene_suite.gd"

class CounterMachine:
	extends RefCounted
	var balance := 0
	var operations := 0

	func rule_deposit(tc: HegelTestCase) -> void:
		var amount: int = tc.draw(Hegel.integers(1, 10))
		if not tc.is_active():
			return
		balance += amount
		operations += 1

	func rule_withdraw(tc: HegelTestCase) -> void:
		var amount: int = tc.draw(Hegel.integers(1, 10))
		if not tc.is_active():
			return
		if not tc.assume(balance >= amount):
			return
		balance -= amount
		operations += 1

	func invariant_balance(tc: HegelTestCase) -> void:
		tc.check_true(balance >= 0, "The balance must not become negative")

func hegel_options() -> Dictionary:
	return {"test_cases": 10, "database": "disabled", "print_blob": false}

func expected_failure(body: Callable) -> HegelResult:
	return Hegel.run("expected_failure", body, {"test_cases": 1, "database": "disabled", "print_blob": false})

func test_async_property(tc: HegelTestCase) -> void:
	var tree := Engine.get_main_loop() as SceneTree
	await tree.process_frame
	tc.check_true(is_instance_valid(tree), "An async property must resume on the SceneTree")

func test_flat_map(tc: HegelTestCase) -> void:
	var generator := Hegel.flat_map(Hegel.integers(0, 5), func(value: int) -> HegelGenerator:
		return Hegel.arrays(Hegel.just(value), 1, 3)
	)
	var values: Array = tc.draw(generator)
	tc.check_true(values.size() >= 1 and values.size() <= 3)
	for value in values:
		tc.check_equal(value, values[0])

func test_godot_values(tc: HegelTestCase) -> void:
	var integers := Hegel.integers(-20, 20)
	var floats := Hegel.floats(-20.0, 20.0)
	var vector_i: Vector2i = tc.draw(Hegel.vector2i(integers))
	var vector3_i: Vector3i = tc.draw(Hegel.vector3i(integers))
	var rect: Rect2 = tc.draw(Hegel.rect2(Hegel.vector2(floats), Hegel.vector2(Hegel.floats(0.0, 10.0))))
	var name: StringName = tc.draw(Hegel.string_name(1, 8, "abc"))
	var packed: PackedInt32Array = tc.draw(Hegel.packed_int32_arrays(integers, 1, 4))
	tc.check_true(vector_i.x >= -20 and vector_i.x <= 20)
	tc.check_true(vector3_i.z >= -20 and vector3_i.z <= 20)
	tc.check_true(rect.size.x >= 0.0 and rect.size.y >= 0.0)
	tc.check_true(String(name).length() >= 1)
	tc.check_true(packed.size() >= 1 and packed.size() <= 4)
	tc.check_approx(1.0, 1.000001)
	tc.check_approx(Vector2(1.0, 2.0), Vector2(1.000001, 2.0))

func test_addon_version(tc: HegelTestCase) -> void:
	tc.check_equal(Hegel.version(), "0.1.3")
	tc.check_false(Hegel.engine_version().is_empty())

func test_unique_arrays(tc: HegelTestCase) -> void:
	var generated: Variant = tc.draw(Hegel.unique_arrays(Hegel.integers(0, 20), 5, 8))
	if not tc.is_active():
		return
	var values: Array = generated
	var seen := {}
	for value in values:
		tc.check_false(seen.has(value), "Unique arrays must not repeat values")
		seen[value] = true
	tc.check_equal(values.size(), seen.size())

func test_string_formats(tc: HegelTestCase) -> void:
	var matched_value: Variant = tc.draw(Hegel.from_regex("[a-c]{2,5}"))
	var email_value: Variant = tc.draw(Hegel.emails())
	var url_value: Variant = tc.draw(Hegel.urls())
	var domain_value: Variant = tc.draw(Hegel.domains())
	if not tc.is_active():
		return
	var matched: String = matched_value
	var email: String = email_value
	var url: String = url_value
	var domain: String = domain_value
	var expression := RegEx.create_from_string("^[a-c]{2,5}$")
	tc.check_true(expression.search(matched) != null, matched)
	tc.check_true(email.contains("@"), email)
	tc.check_true(url.begins_with("http"), url)
	tc.check_true(domain.length() <= 255 and domain.contains("."), domain)

func test_network_values(tc: HegelTestCase) -> void:
	var ipv4_value: Variant = tc.draw(Hegel.ip_addresses(4))
	var ipv6_value: Variant = tc.draw(Hegel.ip_addresses(6))
	var uuid_value: Variant = tc.draw(Hegel.uuids())
	if not tc.is_active():
		return
	var ipv4: String = ipv4_value
	var ipv6: String = ipv6_value
	var uuid: String = uuid_value
	tc.check_true(ipv4.is_valid_ip_address(), ipv4)
	tc.check_true(ipv6.is_valid_ip_address(), ipv6)
	tc.check_equal(uuid.length(), 36)
	tc.check_equal(uuid.count("-"), 4)

func test_stateful_machine(tc: HegelTestCase) -> void:
	var machine := CounterMachine.new()
	tc.stateful(machine, 10)
	tc.check_true(machine.operations > 0, "The engine must run stateful rules")

func test_recursive_values(tc: HegelTestCase) -> void:
	var generator := Hegel.recursive(Hegel.integers(0, 5), func(children: HegelGenerator) -> HegelGenerator:
		return Hegel.arrays(children, 2, 2)
	, 4, 20)
	var value: Variant = tc.draw(generator)
	if not tc.is_active():
		return
	tc.check_true(_recursive_depth(value) <= 5, "Recursive values must respect max_depth")
	tc.check_true(_recursive_leaves(value) <= 20, "Recursive values must respect max_leaves")

func _recursive_depth(value: Variant) -> int:
	if not value is Array:
		return 0
	return 1 + _recursive_depth(value[0])

func _recursive_leaves(value: Variant) -> int:
	if not value is Array:
		return 1
	return _recursive_leaves(value[0]) + _recursive_leaves(value[1])

func test_dates_and_times(tc: HegelTestCase) -> void:
	var date: Dictionary = tc.draw(Hegel.dates({"year": 2020, "month": 2, "day": 1}, {"year": 2020, "month": 3, "day": 1}))
	var time: Dictionary = tc.draw(Hegel.times())
	var datetime: Dictionary = tc.draw(Hegel.datetimes({"year": 2024, "month": 1, "day": 1}, {"year": 2024, "month": 12, "day": 31, "hour": 23, "minute": 59, "second": 59}))
	tc.check_equal(date.year, 2020)
	tc.check_true(date.month in [2, 3])
	tc.check_true(time.hour >= 0 and time.hour <= 23)
	tc.check_equal(time.nanosecond, 0)
	tc.check_equal(datetime.year, 2024)
	tc.check_true(datetime.has("hour") and datetime.has("day"))

func test_nodes_and_signals(tc: HegelTestCase) -> void:
	var node := Node.new()
	add_node(node)
	node.add_user_signal("generated")
	var received: Array[int] = []
	node.connect("generated", func(value: int) -> void: received.append(value))
	var value: int = tc.draw(Hegel.integers())
	node.emit_signal("generated", value)
	tc.check_equal(received, [value])
	tc.check_equal(node.get_parent(), scene_root)

func test_physics(tc: HegelTestCase) -> void:
	var speed: float = tc.draw(Hegel.floats(1.0, 100.0))
	var body := RigidBody2D.new()
	body.gravity_scale = 0.0
	body.linear_velocity = Vector2(speed, 0.0)
	add_node(body)
	await physics_frames(2)
	tc.check_true(body.position.x > 0.0, "A moving body must advance during physics frames")

func test_simulated_controller_packet(tc: HegelTestCase) -> void:
	var packet := {
		"t": "in",
		"seq": tc.draw(Hegel.integers(0, 1000000)),
		"device": tc.draw(Hegel.text(1, 12, "abc")),
	}
	var receiver := PacketPeerUDP.new()
	var sender := PacketPeerUDP.new()
	tc.check_equal(receiver.bind(0, "127.0.0.1"), OK)
	tc.check_equal(sender.bind(0, "127.0.0.1"), OK)
	sender.set_dest_address("127.0.0.1", receiver.get_local_port())
	tc.check_equal(sender.put_packet(JSON.stringify(packet).to_utf8_buffer()), OK)
	for _attempt in 10:
		if receiver.get_available_packet_count() > 0:
			break
		await process_frames()
	tc.check_true(receiver.get_available_packet_count() > 0, "The local UDP packet must arrive")
	if receiver.get_available_packet_count() > 0:
		var decoded: Variant = JSON.parse_string(receiver.get_packet().get_string_from_utf8())
		tc.check_equal(decoded.t, packet.t)
		tc.check_equal(decoded.device, packet.device)
		tc.check_equal(int(decoded.seq), packet.seq)
	receiver.close()
	sender.close()

func test_assertion_helpers(tc: HegelTestCase) -> void:
	tc.check_true(true)
	tc.check_false(false)
	tc.check_equal(2 + 2, 4)
	tc.check_not_equal(2, 3)
	tc.check_equal(1.0, 1)
	tc.check_not_equal(1.0, 2)

func test_numeric_type_diagnostic(tc: HegelTestCase) -> void:
	var result := expected_failure(func(context: HegelTestCase) -> void:
		context.check_not_equal(1.0, 1)
	)
	tc.check_equal(result.status, HegelResult.FAILED)
	tc.check_true(result.output.contains("Did not expect 1 (int), got 1.0 (float)"), result.output)

func test_reduction_can_reject_a_draw(tc: HegelTestCase) -> void:
	var result := Hegel.run("reduction_draw", func(context: HegelTestCase) -> void:
		var values: Array = context.draw(Hegel.arrays(Hegel.integers(0, 20), 1, 20))
		values[0] = 5
		context.check_equal(values[0], 6)
	, {"seed": 42, "test_cases": 1, "database": "disabled", "print_blob": false})
	tc.check_equal(result.status, HegelResult.FAILED)
	tc.check_false(result.output.contains("Out of bounds"), result.output)
	tc.check_false(result.output.contains("Invalid assignment"), result.output)

func test_multiline_failure_is_reported(tc: HegelTestCase) -> void:
	var result := expected_failure(func(context: HegelTestCase) -> void:
		context.fail("first line\nsecond line")
	)
	tc.check_equal(result.status, HegelResult.FAILED)
	tc.check_true(result.output.contains("second line"), result.output)

func test_check_failure_is_captured(tc: HegelTestCase) -> void:
	var result := expected_failure(func(context: HegelTestCase) -> void:
		context.check_equal(1, 2)
	)
	tc.check_equal(result.status, HegelResult.FAILED)
	tc.check_true(result.output.contains("Expected 2, got 1"), result.output)
	tc.check_true(result.output.contains("res://tests/properties.gd:"), result.output)

func test_returned_false_is_captured(tc: HegelTestCase) -> void:
	var result := expected_failure(func(_context: HegelTestCase) -> bool:
		return false
	)
	tc.check_equal(result.status, HegelResult.FAILED)
	tc.check_true(result.output.contains("Property returned false"), result.output)

func test_invalid_engine_setting(tc: HegelTestCase) -> void:
	var result := Hegel.run("invalid_setting", func(_context: HegelTestCase) -> void:
		pass
	, {"test_cases": 0, "database": "disabled"})
	tc.check_equal(result.status, HegelResult.ERROR)
	tc.check_false(result.message.is_empty())

func test_stopped_draw_ends_the_property(tc: HegelTestCase) -> void:
	var result := Hegel.run("stopped_draw", func(context: HegelTestCase) -> void:
		var even := Hegel.filter(Hegel.integers(0, 20), func(value: int) -> bool: return value % 2 == 0)
		var value: int = context.draw(even)
		context.check_equal(value % 2, 0)
	, {"seed": 1, "test_cases": 20, "database": "disabled", "print_blob": false})
	tc.check_equal(result.status, HegelResult.PASSED)

func test_default_integer_range(tc: HegelTestCase) -> void:
	var values: Array = tc.draw(Hegel.arrays(Hegel.integers(), 8, 8))
	for value in values:
		tc.check_true(value >= -2147483648 and value <= 2147483647, "integers() must stay in the 32-bit signed range")

func test_explicit_rejection(tc: HegelTestCase) -> void:
	var value: int = tc.draw(Hegel.integers(0, 100))
	if not tc.assume(value % 2 == 0):
		return
	tc.check_equal(value % 2, 0)

func test_shrinking_and_replay(tc: HegelTestCase) -> void:
	var property := func(context: HegelTestCase) -> void:
		var value: int = context.draw(Hegel.integers(0, 1000000))
		context.check(value < 25, "The value must be below 25")
	var options := {"seed": 7, "test_cases": 1000, "database": "disabled", "print_blob": false}
	var result := Hegel.run("shrinking", property, options)
	tc.check_equal(result.status, HegelResult.FAILED)
	tc.check_true(result.output.contains("draw_1 = 25"), result.output)
	tc.check_equal(result.reproduction_blobs.size(), 1)
	if result.reproduction_blobs.size() != 1:
		return
	var replay := Hegel.run("shrinking", property, {"replay": result.reproduction_blobs[0], "database": "disabled", "print_blob": false})
	tc.check_equal(replay.status, HegelResult.FAILED)
	tc.check_true(replay.output.contains("draw_1 = 25"), replay.output)
	var corrected := Hegel.run("shrinking", func(context: HegelTestCase) -> void:
		var value: int = context.draw(Hegel.integers(0, 1000000))
		context.check(value <= 1000000, "The corrected property must pass")
	, {"replay": result.reproduction_blobs[0], "database": "disabled", "print_blob": false})
	tc.check_equal(corrected.status, HegelResult.ERROR)

func test_godot_assert_is_captured(tc: HegelTestCase) -> void:
	var result := expected_failure(func(_context: HegelTestCase) -> void:
		assert(false, "Expected assertion")
	)
	tc.check_equal(result.status, HegelResult.FAILED)
	tc.check_true(result.output.contains("Expected assertion"), result.output)
