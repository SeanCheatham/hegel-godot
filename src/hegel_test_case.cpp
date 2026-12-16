#include "hegel_test_case.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/char_string.hpp>

#include "hegel_generator.h"

using namespace godot;

void HegelTestCase::_bind_methods() {
    ClassDB::bind_method(D_METHOD("draw", "generator"), &HegelTestCase::draw);
    ClassDB::bind_method(D_METHOD("assume", "condition"), &HegelTestCase::assume);
    ClassDB::bind_method(D_METHOD("check", "condition", "message"), &HegelTestCase::check, DEFVAL("Check failed"));
    ClassDB::bind_method(D_METHOD("check_true", "condition", "message"), &HegelTestCase::check_true, DEFVAL("Expected true"));
    ClassDB::bind_method(D_METHOD("check_false", "condition", "message"), &HegelTestCase::check_false, DEFVAL("Expected false"));
    ClassDB::bind_method(D_METHOD("check_equal", "actual", "expected", "message"), &HegelTestCase::check_equal, DEFVAL(""));
    ClassDB::bind_method(D_METHOD("check_not_equal", "actual", "expected", "message"), &HegelTestCase::check_not_equal, DEFVAL(""));
    ClassDB::bind_method(D_METHOD("fail", "message"), &HegelTestCase::fail);
    ClassDB::bind_method(D_METHOD("note", "message"), &HegelTestCase::note);
    ClassDB::bind_method(D_METHOD("event", "label"), &HegelTestCase::event);
    ClassDB::bind_method(D_METHOD("event_value", "label", "value"), &HegelTestCase::event_value);
    ClassDB::bind_method(D_METHOD("target", "value", "label"), &HegelTestCase::target, DEFVAL(""));
    ClassDB::bind_method(D_METHOD("is_active"), &HegelTestCase::is_active);
    ClassDB::bind_method(D_METHOD("get_failure_message"), &HegelTestCase::get_failure_message);

    BIND_CONSTANT(ACTIVE);
    BIND_CONSTANT(INVALID);
    BIND_CONSTANT(OVERRUN);
    BIND_CONSTANT(FAILED);
    BIND_CONSTANT(ERROR);
}

void HegelTestCase::initialize(hegel_context_t *p_context, hegel_test_case_t *p_test_case) {
    context = p_context;
    test_case = p_test_case;
    handle_result(hegel_test_case_wants_output(context, test_case, &wants_output));
    handle_result(hegel_test_case_wants_detail(context, test_case, &wants_detail));
}

String HegelTestCase::last_error() const {
    hegel_string_t error = hegel_context_last_error(context);
    return String::utf8(error.data, error.len);
}

bool HegelTestCase::handle_result(hegel_result_t result) {
    if (result == HEGEL_OK) {
        return true;
    }
    if (result == HEGEL_E_STOP_TEST) {
        state = OVERRUN;
    } else if (result == HEGEL_E_ASSUME) {
        state = INVALID;
    } else {
        state = ERROR;
        failure_message = last_error();
        if (failure_message.is_empty()) {
            failure_message = "Hegel engine call failed with code " + String::num_int64(result);
        }
    }
    return false;
}

bool HegelTestCase::draw_internal(const Ref<HegelGenerator> &generator, Variant &out) {
    if (state != ACTIVE) {
        return false;
    }
    if (generator.is_null()) {
        state = ERROR;
        failure_message = "A generator is required";
        return false;
    }
    return generator->draw(*this, out);
}

Variant HegelTestCase::draw(const Ref<HegelGenerator> &generator) {
    Variant value;
    if (!draw_internal(generator, value)) {
        return Variant();
    }
    if (wants_output) {
        note("draw_" + String::num_int64(++draw_count) + " = " + value.stringify());
    }
    return value;
}

bool HegelTestCase::assume(bool condition) {
    if (!condition && state == ACTIVE) {
        state = INVALID;
    }
    return condition;
}

bool HegelTestCase::check(bool condition, const String &message) {
    if (!condition && state == ACTIVE) {
        state = FAILED;
        failure_message = message;
    }
    return condition;
}

void HegelTestCase::fail(const String &message) {
    check(false, message);
}

bool HegelTestCase::check_true(bool condition, const String &message) {
    return check(condition, message);
}

bool HegelTestCase::check_false(bool condition, const String &message) {
    return check(!condition, message);
}

bool HegelTestCase::check_equal(const Variant &actual, const Variant &expected, const String &message) {
    String diagnostic = message;
    if (diagnostic.is_empty()) {
        diagnostic = "Expected " + expected.stringify() + ", got " + actual.stringify();
    }
    return check(actual == expected, diagnostic);
}

bool HegelTestCase::check_not_equal(const Variant &actual, const Variant &expected, const String &message) {
    String diagnostic = message;
    if (diagnostic.is_empty()) {
        diagnostic = "Did not expect " + expected.stringify();
    }
    return check(actual != expected, diagnostic);
}

void HegelTestCase::capture_failure(const String &message, const String &origin) {
    if (state != ACTIVE) {
        return;
    }
    state = FAILED;
    failure_message = message;
    failure_origin = origin;
}

void HegelTestCase::reject() {
    if (state == ACTIVE) {
        state = INVALID;
    }
}

void HegelTestCase::note(const String &message) {
    if (state != ACTIVE || !wants_output) {
        return;
    }
    CharString bytes = message.utf8();
    hegel_string_t text = {bytes.get_data(), static_cast<size_t>(bytes.length())};
    handle_result(hegel_note(context, test_case, text));
}

void HegelTestCase::event(const String &label) {
    if (state != ACTIVE) {
        return;
    }
    CharString bytes = label.utf8();
    hegel_string_t text = {bytes.get_data(), static_cast<size_t>(bytes.length())};
    handle_result(hegel_event(context, test_case, text));
}

void HegelTestCase::event_value(const String &label, double value) {
    if (state != ACTIVE) {
        return;
    }
    CharString bytes = label.utf8();
    hegel_string_t text = {bytes.get_data(), static_cast<size_t>(bytes.length())};
    handle_result(hegel_event_value(context, test_case, value, text));
}

void HegelTestCase::target(double value, const String &label) {
    if (state != ACTIVE) {
        return;
    }
    CharString bytes = label.utf8();
    hegel_string_t text = {bytes.get_data(), static_cast<size_t>(bytes.length())};
    handle_result(hegel_target(context, test_case, value, text));
}

bool HegelTestCase::is_active() const {
    return state == ACTIVE;
}

HegelTestCase::State HegelTestCase::get_state() const {
    return state;
}

String HegelTestCase::get_failure_message() const {
    return failure_message;
}

String HegelTestCase::get_failure_origin() const {
    return failure_origin;
}

bool HegelTestCase::should_capture_output() const {
    return wants_output;
}

bool HegelTestCase::should_capture_detail() const {
    return wants_detail;
}
