# Hegel for Godot

Hegel for Godot provides property-based testing for GDScript. The native Hegel engine generates values, shrinks failures, saves counterexamples, and replays failures.

## Requirements

- Godot 4.5 or later.
- A release archive for your operating system and processor.
- CMake 3.22 or later, a C++17 compiler, and Rust for a source build.

## Install a release

1. Download the release archive for your operating system and processor.
2. Extract `addons/hegel` into the Godot project.
3. Open the project in Godot. Godot loads the GDExtension during the resource scan.
4. Add `.hegel/` to `.gitignore`.

The project does not need Rust after installation.

## Build from source

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
mkdir -p .godot
printf 'res://addons/hegel/hegel.gdextension\n' > .godot/extension_list.cfg
godot --headless --path . --editor --quit
```

CMake downloads the pinned native Hegel engine and verifies its SHA-256 hash. Set `HEGEL_BUILD_ENGINE=ON` to fetch and build the engine source with Cargo. Set `HEGEL_ROOT` to a Hegel monorepo checkout to use that source. Set `HEGEL_LIBRARY` and `HEGEL_INCLUDE_DIR` to use an existing engine build.

## Write properties

Create a suite with methods that start with `test_`:

```gdscript
extends RefCounted

func hegel_options() -> Dictionary:
	return {"test_cases": 100}

func test_array_reversal(tc: HegelTestCase) -> void:
	var values: Array = tc.draw(Hegel.arrays(Hegel.integers(-100, 100), 1, 20))
	var original := values.duplicate()
	values.reverse()
	values.reverse()
	tc.check_equal(values, original)
```

Run the suite with its script path:

```sh
godot --headless --path . --script res://addons/hegel/hegel_runner.gd -- res://tests/properties.gd
```

Exit codes: 0 passed, 1 failed, 2 load error or bad option.

To use a custom SceneTree script, call `run_script()` without a preloaded suite:

```gdscript
extends SceneTree

const Runner := preload("res://addons/hegel/hegel_test_runner.gd")

func _initialize() -> void:
	_run.call_deferred()

func _run() -> void:
	quit(await Runner.run_script("res://tests/properties.gd"))
```

Use `run_suites()` to run several suites with one filter and one result count:

```gdscript
quit(await Runner.run_suites([
	"res://tests/properties.gd",
	"res://tests/more_properties.gd",
]))
```

The command-line runner also accepts several suite paths. Failure reports and database keys include the suite path.

## Assertions and errors

Use these `HegelTestCase` methods:

- `check(condition, message)`
- `check_true(condition, message)`
- `check_false(condition, message)`
- `check_equal(actual, expected, message)`
- `check_not_equal(actual, expected, message)`
- `check_approx(actual, expected, message, tolerance)`
- `fail(message)`

`check_equal()` and `check_not_equal()` use GDScript equality rules. Numeric values of different types can be equal, so `tc.check_equal(1.0, 1)` passes. A failed comparison shows both types when the Variant types differ. `check_approx()` compares floats, `Vector2`, `Vector3`, `Color`, and `Rect2` with a tolerance. The default tolerance is `0.00001`.

A property can also return `false` to report a failure. Failure reports include the source file and line of the failed check. Hegel captures GDScript runtime errors, `push_error()`, and failed Godot `assert()` calls through the Godot logger.

`assume(condition)` rejects a case that misses a precondition. A filter, an assumption, or shrinking can stop a draw. `tc.draw()` then ends the property, so the next line can assign the result to the type you need:

```gdscript
var value: int = tc.draw(Hegel.integers(-100, 100))
var values: Array = tc.draw(Hegel.arrays(Hegel.integers(-100, 100)))
```

`tc.is_active()` is still available when a property must clean up after a stopped case.

## Run properties asynchronously

The suite runner supports `await` in properties and hooks. It also supports these optional methods:

- `before_each(tc)` creates test resources.
- `after_each(tc)` releases test resources. It runs after failures too.

Extend `hegel_scene_suite.gd` to create a separate scene root for each case:

```gdscript
extends "res://addons/hegel/hegel_scene_suite.gd"

func test_signal(tc: HegelTestCase) -> void:
	var node := Node.new()
	add_node(node)
	await process_frames()
	tc.check_true(is_instance_valid(node))
```

The scene helper provides `add_node()`, `instantiate()`, `process_frames()`, and `physics_frames()`.

Use `Hegel.run(name, callable, options)` for a synchronous standalone property. Use the suite runner for properties that contain `await`.

## Generators

Primitive generators:

- `integers(minimum, maximum)`
- `floats(minimum, maximum, allow_nan, allow_infinity, exclude_min, exclude_max)`
- `booleans(probability)`
- `text(min_size, max_size, alphabet)`
- `binary(min_size, max_size)`
- `just(value)`
- `sampled_from(values)`

`integers()` draws from the 32-bit signed range. Pass both bounds for a wider range.

Collection generators:

- `arrays(elements, min_size, max_size)`
- `unique_arrays(elements, min_size, max_size, key)`
- `dictionaries(keys, values, min_size, max_size)`
- `packed_int32_arrays(elements, min_size, max_size)`
- `packed_int64_arrays(elements, min_size, max_size)`
- `packed_float32_arrays(elements, min_size, max_size)`
- `packed_float64_arrays(elements, min_size, max_size)`
- `packed_string_arrays(elements, min_size, max_size)`
- `packed_vector2_arrays(elements, min_size, max_size)`
- `packed_vector3_arrays(elements, min_size, max_size)`
- `packed_color_arrays(elements, min_size, max_size)`

`binary()` draws a `PackedByteArray`.

Combinators:

- `optional(source, probability)`
- `one_of(generators)`
- `map(source, function)`
- `flat_map(source, function)`
- `filter(source, predicate)`
- `composite(function)`
- `recursive(leaf, branch, max_depth, max_leaves)`

Godot value generators:

- `vector2(components)`
- `vector3(components)`
- `vector2i(components)`
- `vector3i(components)`
- `rect2(position, size)`
- `color(components)`
- `string_name(min_size, max_size, alphabet)`

Format generators:

- `from_regex(pattern, fullmatch)`
- `emails()`
- `urls()`
- `domains(max_length)`
- `ip_addresses(version)` with version 0, 4, or 6
- `uuids(version)` with version 0 for any supported version

Date and time generators:

- `dates(minimum, maximum)`
- `times(minimum, maximum, precision)`
- `datetimes(minimum, maximum, precision)`

Date and time values are Dictionaries with `year`, `month`, `day`, `hour`, `minute`, `second`, and `nanosecond`. An empty bound is the full range. `precision` runs from 0 (nanoseconds) to 5 (hours); the default, 3, is seconds.

## Stateful testing

Define methods that start with `rule_` and `invariant_`. Then call `tc.stateful(machine, step_count)`:

```gdscript
class Counter:
	extends RefCounted
	var value := 0

	func rule_increment(tc: HegelTestCase) -> void:
		value += tc.draw(Hegel.integers(1, 5))

	func invariant_valid(tc: HegelTestCase) -> void:
		tc.check_true(value >= 0)
```

Stateful rules run sequentially and synchronously. A failed assumption rejects the current rule. Invariants run on the initial state, sampled intermediate states, and the final state.

## Settings

Pass settings in `hegel_options()`, a method named `<property>_options()`, or command-line options. Command-line values have the highest priority.

Supported command-line options:

```text
--filter=TEXT
--list
--test-cases=N
--seed=N
--database=PATH
--replay=BLOB
--junit=PATH
--time-limit=SECONDS
--statistics
--quiet
```

Use `--database=disabled` to turn off saved examples. A filter can match the method name or the full name from the report, such as `res://tests/properties.gd::test_array_reversal`. `--list` prints the matching property names. `--replay` requires `--filter`. `--time-limit` fails a property when its wall-clock time, measured after the property returns, exceeds the limit in seconds. It does not interrupt a property that is still running.

A failure report prints a replay command with the full-name filter when `print_blob` is enabled:

```text
Reproduce with --filter=res://tests/properties.gd::test_array_reversal --replay=BLOB
```

A replay returns exit code 2 when the failure does not occur again. This can happen after you fix the code. A full run with the same seed can then pass.

The options Dictionary also accepts Hegel profile and engine settings such as `profile`, `phases`, `derandomize`, `verbosity`, `print_blob`, and `suppress_health_check`.

`Hegel.version()` returns the addon version. `Hegel.engine_version()` returns the native Hegel engine version.

## Development checks

```sh
python3 scripts/check_tests.py --godot godot
```

The test driver builds no files. Build the GDExtension before you run it. The driver checks the examples, regression properties, expected failure exit code, and invalid-option exit code.

## Releases

Push a tag that starts with `v` to run `.github/workflows/release.yml`. The workflow builds and tests macOS, Linux, and Windows packages against Godot 4.5.1 and 4.7.2. It attaches each addon archive and its SHA-256 checksum to the GitHub release.
