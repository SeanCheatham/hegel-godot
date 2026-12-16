#include "hegel_error_logger.h"

#include "hegel_test_case.h"

using namespace godot;

void HegelErrorLogger::_bind_methods() {
}

void HegelErrorLogger::start(HegelTestCase *p_test_case) {
    previous = active;
    active = this;
    test_case = p_test_case;
}

void HegelErrorLogger::stop() {
    if (active == this) {
        active = previous;
    }
    previous = nullptr;
    test_case = nullptr;
}

void HegelErrorLogger::_log_error(const String &, const String &p_file, int32_t p_line,
        const String &p_code, const String &p_rationale, bool, int32_t p_error_type,
        const TypedArray<Ref<ScriptBacktrace>> &) {
    if (!test_case || active != this || p_error_type == ERROR_TYPE_WARNING) {
        return;
    }
    String message = p_code;
    if (!p_rationale.is_empty() && p_rationale != p_code) {
        message += ": " + p_rationale;
    }
    String origin = p_file + String(":") + String::num_int64(p_line);
    test_case->capture_failure(message, origin);
}

void HegelErrorLogger::_log_message(const String &, bool) {
}
