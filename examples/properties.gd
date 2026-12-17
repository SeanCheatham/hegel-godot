extends RefCounted

func hegel_options() -> Dictionary:
	return {"test_cases": 100}

func test_integer_addition(tc: HegelTestCase) -> void:
	var left: int = tc.draw(Hegel.integers(-1000000, 1000000))
	var right: int = tc.draw(Hegel.integers(-1000000, 1000000))
	tc.check(left + right == right + left, "Integer addition must commute")

func test_array_reversal(tc: HegelTestCase) -> void:
	var generated: Variant = tc.draw(Hegel.arrays(Hegel.integers(-100, 100), 1, 20))
	if not tc.is_active():
		return
	var values: Array = generated
	var original := values.duplicate()
	values.reverse()
	values.reverse()
	tc.check(values == original, "Two reversals must restore an Array")

func test_text_alphabet(tc: HegelTestCase) -> void:
	var value: String = tc.draw(Hegel.text(0, 32, "abc"))
	for index in value.length():
		if not tc.check(value[index] in ["a", "b", "c"], "Text must use its alphabet"):
			return

func test_filtered_integers(tc: HegelTestCase) -> void:
	var even := Hegel.filter(Hegel.integers(-100, 100), func(value: int) -> bool: return value % 2 == 0)
	var generated: Variant = tc.draw(even)
	if not tc.is_active():
		return
	var value: int = generated
	tc.check(value % 2 == 0, "A filter must apply its predicate")

func test_composite_pair(tc: HegelTestCase) -> void:
	var pair := Hegel.composite(func(context: HegelTestCase) -> Dictionary:
		var key: String = context.draw(Hegel.text(1, 8, "xyz"))
		var value: int = context.draw(Hegel.integers())
		return {key: value}
	)
	var value: Dictionary = tc.draw(pair)
	tc.check(value.size() == 1, "A composite generator must return its value")

func test_vector2(tc: HegelTestCase) -> void:
	var components := Hegel.floats(-1000.0, 1000.0)
	var value: Vector2 = tc.draw(Hegel.vector2(components))
	tc.check(is_finite(value.length()) and value.length() >= 0.0, "Vector2 length must be finite and non-negative")

func test_optional(tc: HegelTestCase) -> void:
	var value: Variant = tc.draw(Hegel.optional(Hegel.just("value")))
	tc.check(value == null or value == "value", "An optional value must be null or its source value")
