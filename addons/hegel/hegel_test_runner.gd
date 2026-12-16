extends RefCounted

static func run(suite: Object, arguments: PackedStringArray = PackedStringArray()) -> int:
	if arguments.is_empty():
		arguments = OS.get_cmdline_user_args()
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
			return 0
		else:
			push_error("Unknown option: " + argument)
			return 2
	var defaults: Dictionary = {}
	if suite.has_method("hegel_options"):
		defaults.merge(suite.hegel_options(), true)

	var names: Array[String] = []
	for method in suite.get_method_list():
		var method_name: String = method.name
		if method_name.begins_with("test_") and (name_filter.is_empty() or method_name.contains(name_filter)):
			names.append(method_name)
	names.sort()
	if names.is_empty():
		push_error("No properties match the filter.")
		return 2

	var failed := 0
	for property_name in names:
		var options := defaults.duplicate()
		var options_method := property_name + "_options"
		if suite.has_method(options_method):
			options.merge(suite.call(options_method), true)
		options.merge(overrides, true)
		var result: HegelResult = await _run_property(suite, property_name, options)
		if result.passed():
			print("PASS ", property_name)
		else:
			failed += 1
			print("FAIL ", property_name, ": ", result.message)
	print("Hegel: ", names.size() - failed, " passed, ", failed, " failed")
	return 1 if failed > 0 else 0

static func _run_property(suite: Object, property_name: String, options: Dictionary) -> HegelResult:
	var execution := Hegel.start(property_name, options)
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
