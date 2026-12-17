extends RefCounted

static func run(suite: Object, arguments: PackedStringArray = PackedStringArray()) -> int:
	return await run_suites([suite], arguments)

static func run_script(script_path: String, arguments: PackedStringArray = PackedStringArray()) -> int:
	return await run_suites([script_path], arguments)

static func run_suites(sources: Array, arguments: PackedStringArray = PackedStringArray()) -> int:
	if arguments.is_empty():
		arguments = OS.get_cmdline_user_args()
	var parsed := _parse_arguments(arguments)
	if parsed.has("exit_code"):
		return parsed.exit_code
	var overrides: Dictionary = parsed.overrides
	var name_filter: String = parsed.name_filter

	var properties: Array[Dictionary] = []
	var errors := 0
	for source in sources:
		var loaded := _load_suite(source)
		if loaded.is_empty():
			errors += 1
			continue
		var suite: Object = loaded.suite
		var suite_path: String = loaded.path
		var defaults: Dictionary = {}
		if suite.has_method("hegel_options"):
			defaults.merge(suite.hegel_options(), true)
		for method in suite.get_method_list():
			var property_name: String = method.name
			if not property_name.begins_with("test_"):
				continue
			if not name_filter.is_empty() and not property_name.contains(name_filter):
				continue
			var display_name := property_name
			if not suite_path.is_empty():
				display_name = suite_path + "::" + property_name
			properties.append({
				"suite": suite,
				"name": property_name,
				"display_name": display_name,
				"defaults": defaults,
			})

	if properties.is_empty():
		if errors == 0:
			push_error("No properties match the filter.")
		return 2
	properties.sort_custom(func(left: Dictionary, right: Dictionary) -> bool:
		return left.display_name < right.display_name
	)

	var passed := 0
	var failed := 0
	for property in properties:
		var suite: Object = property.suite
		var property_name: String = property.name
		var options: Dictionary = property.defaults.duplicate()
		var options_method := property_name + "_options"
		if suite.has_method(options_method):
			options.merge(suite.call(options_method), true)
		options.merge(overrides, true)
		var result: HegelResult = await _run_property(suite, property_name, options, property.display_name)
		if result.passed():
			passed += 1
			print("PASS ", property.display_name)
		else:
			if result.status == HegelResult.ERROR:
				errors += 1
			else:
				failed += 1
			print("FAIL ", property.display_name, ": ", result.message)
	print("Hegel: ", passed, " passed, ", failed, " failed, ", errors, " errors")
	if errors > 0:
		return 2
	return 1 if failed > 0 else 0

static func _parse_arguments(arguments: PackedStringArray) -> Dictionary:
	var overrides: Dictionary = {}
	var name_filter := ""
	for argument in arguments:
		if argument == "--statistics":
			overrides.show_statistics = true
		elif argument == "--quiet":
			overrides.verbosity = "quiet"
		elif argument.begins_with("--test-cases="):
			overrides.test_cases = argument.trim_prefix("--test-cases=")
		elif argument.begins_with("--seed="):
			overrides.seed = argument.trim_prefix("--seed=")
		elif argument.begins_with("--database="):
			overrides.database = argument.trim_prefix("--database=")
		elif argument.begins_with("--replay="):
			overrides.replay = argument.trim_prefix("--replay=")
		elif argument.begins_with("--filter="):
			name_filter = argument.trim_prefix("--filter=")
		elif argument == "--help":
			print("Options: --filter=TEXT --test-cases=N --seed=N --database=PATH --replay=BLOB --statistics --quiet")
			return {"exit_code": 0}
		else:
			push_error("Unknown option: " + argument)
			return {"exit_code": 2}
	return {"overrides": overrides, "name_filter": name_filter}

static func _load_suite(source: Variant) -> Dictionary:
	var suite: Object
	var suite_path := ""
	if source is String:
		suite_path = source
		var resource := ResourceLoader.load(suite_path, "Script")
		if not resource is Script or not resource.can_instantiate():
			push_error("Cannot load test suite: " + suite_path)
			return {}
		suite = resource.new()
		suite_path = resource.resource_path
	elif source is Object:
		suite = source
		var script := suite.get_script()
		if script is Script:
			suite_path = script.resource_path
	else:
		push_error("A test suite must be an Object or a script path.")
		return {}
	return {"suite": suite, "path": suite_path}

static func _run_property(suite: Object, property_name: String, options: Dictionary, display_name: String = "") -> HegelResult:
	if display_name.is_empty():
		display_name = property_name
	var execution := Hegel.start(display_name, options)
	while true:
		var tc: HegelTestCase = execution.next()
		if tc == null:
			break
		if suite.has_method("before_each"):
			await _wait_for(suite.call("before_each", tc))
		var returned: Variant
		if tc.is_active():
			returned = await _wait_for(suite.call(property_name, tc))
		if suite.has_method("after_each"):
			var cleanup: Variant = await _wait_for(suite.call("after_each", tc))
			if cleanup is bool and not cleanup:
				returned = false
		execution.complete(tc, returned)
	return execution.finish()

static func _wait_for(value: Variant) -> Variant:
	if value is Object and value.get_class() == "GDScriptFunctionState":
		return await value
	return value
