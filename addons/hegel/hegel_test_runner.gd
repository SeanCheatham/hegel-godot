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
	var list_only: bool = parsed.list_only
	var junit_path: String = parsed.junit_path
	var time_limit: float = parsed.time_limit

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
			var display_name := property_name
			if not suite_path.is_empty():
				display_name = suite_path + "::" + property_name
			if not name_filter.is_empty() and not display_name.contains(name_filter):
				continue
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

	if list_only:
		for property in properties:
			print(property.display_name)
		return 2 if errors > 0 else 0

	var passed := 0
	var failed := 0
	var cases: Array[Dictionary] = []
	for property in properties:
		var suite: Object = property.suite
		var property_name: String = property.name
		var options: Dictionary = property.defaults.duplicate()
		var options_method := property_name + "_options"
		if suite.has_method(options_method):
			options.merge(suite.call(options_method), true)
		options.merge(overrides, true)
		var started := Time.get_ticks_msec()
		var result: HegelResult = await _run_property(suite, property_name, options, property.display_name)
		var elapsed := (Time.get_ticks_msec() - started) / 1000.0
		var timed_out := time_limit > 0.0 and elapsed > time_limit
		var message: String = result.message
		var status: int = result.status
		if timed_out:
			status = HegelResult.ERROR
			message = "%s exceeded the time limit of %s seconds after %s seconds" % [property.display_name, time_limit, elapsed]
		cases.append({
			"name": property.display_name,
			"time": elapsed,
			"status": status,
			"message": message,
			"output": result.output,
			"passed": result.passed() and not timed_out,
		})
		if result.passed() and not timed_out:
			passed += 1
			print("PASS ", property.display_name)
		else:
			if status == HegelResult.ERROR:
				errors += 1
			else:
				failed += 1
			print("FAIL ", property.display_name, ": ", message)
	print("Hegel: ", passed, " passed, ", failed, " failed, ", errors, " errors")
	if not junit_path.is_empty() and not _write_junit(junit_path, cases, passed, failed, errors):
		return 2
	if errors > 0:
		return 2
	return 1 if failed > 0 else 0

static func _parse_arguments(arguments: PackedStringArray) -> Dictionary:
	var overrides: Dictionary = {}
	var name_filter := ""
	var list_only := false
	var junit_path := ""
	var time_limit := 0.0
	for argument in arguments:
		if argument == "--statistics":
			overrides.show_statistics = true
		elif argument == "--quiet":
			overrides.verbosity = "quiet"
		elif argument == "--list":
			list_only = true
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
		elif argument.begins_with("--junit="):
			junit_path = argument.trim_prefix("--junit=")
		elif argument.begins_with("--time-limit="):
			time_limit = argument.trim_prefix("--time-limit=").to_float()
			if time_limit <= 0.0:
				push_error("Time limit must be a positive number of seconds.")
				return {"exit_code": 2}
		elif argument == "--help":
			print("Options: --filter=TEXT --list --test-cases=N --seed=N --database=PATH --replay=BLOB --junit=PATH --time-limit=SECONDS --statistics --quiet")
			return {"exit_code": 0}
		else:
			push_error("Unknown option: " + argument)
			return {"exit_code": 2}
	if overrides.has("replay") and name_filter.is_empty():
		push_error("--replay requires --filter.")
		return {"exit_code": 2}
	return {
		"overrides": overrides,
		"name_filter": name_filter,
		"list_only": list_only,
		"junit_path": junit_path,
		"time_limit": time_limit,
	}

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
		tc.restore_error_output()
		var returned: Variant
		if tc.is_active():
			returned = await _wait_for(suite.call(property_name, tc))
		tc.restore_error_output()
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

static func _xml_escape(value: String) -> String:
	return value.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;").replace("\"", "&quot;")

static func _write_junit(path: String, cases: Array[Dictionary], passed: int, failed: int, errors: int) -> bool:
	var xml := "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
	xml += "<testsuite name=\"Hegel\" tests=\"%d\" failures=\"%d\" errors=\"%d\">\n" % [cases.size(), failed, errors]
	for case in cases:
		xml += "\t<testcase name=\"%s\" time=\"%s\">\n" % [_xml_escape(case.name), case.time]
		if not case.passed:
			var tag := "error" if case.status == HegelResult.ERROR else "failure"
			xml += "\t\t<%s message=\"%s\">%s</%s>\n" % [tag, _xml_escape(case.message), _xml_escape(case.output), tag]
		xml += "\t</testcase>\n"
	xml += "</testsuite>\n"
	var file := FileAccess.open(path, FileAccess.WRITE)
	if file == null:
		push_error("Cannot write JUnit report: " + path)
		return false
	file.store_string(xml)
	return true
