extends RefCounted

static func failure_location() -> String:
	for frame in get_stack():
		var source := String(frame.get("source", ""))
		if source.is_empty() or source == "res://addons/hegel/hegel_stack.gd":
			continue
		return "%s:%d" % [source, int(frame.get("line", 0))]
	return ""
