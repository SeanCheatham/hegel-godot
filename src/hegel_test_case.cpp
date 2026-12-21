#include "hegel_test_case.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/script.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "hegel_generator.h"

using namespace godot;

namespace {

String caller_location() {
    Ref<Script> script = ResourceLoader::get_singleton()->load("res://addons/hegel/hegel_stack.gd");
    if (script.is_null()) {
        return String();
    }
    return script->call("failure_location");
}

bool values_equal(const Variant &actual, const Variant &expected) {
    Variant result;
    bool valid = false;
    Variant::evaluate(Variant::OP_EQUAL, actual, expected, result, valid);
    return valid && bool(result);
}

String with_type(const Variant &value, bool show_type) {
    String description = value.stringify();
    if (show_type) {
        description += " (" + Variant::get_type_name(value.get_type()) + ")";
    }
    return description;
}

bool numbers_approx(double actual, double expected, double tolerance) {
    return Math::is_equal_approx(actual, expected, tolerance);
}

bool values_approx(const Variant &actual, const Variant &expected, double tolerance) {
    if ((actual.get_type() == Variant::FLOAT || actual.get_type() == Variant::INT) &&
            (expected.get_type() == Variant::FLOAT || expected.get_type() == Variant::INT)) {
        return numbers_approx(actual, expected, tolerance);
    }
    if (actual.get_type() == Variant::VECTOR2 && expected.get_type() == Variant::VECTOR2) {
        Vector2 left = actual;
        Vector2 right = expected;
        return numbers_approx(left.x, right.x, tolerance) && numbers_approx(left.y, right.y, tolerance);
    }
    if (actual.get_type() == Variant::VECTOR3 && expected.get_type() == Variant::VECTOR3) {
        Vector3 left = actual;
        Vector3 right = expected;
        return numbers_approx(left.x, right.x, tolerance) && numbers_approx(left.y, right.y, tolerance) &&
                numbers_approx(left.z, right.z, tolerance);
    }
    if (actual.get_type() == Variant::COLOR && expected.get_type() == Variant::COLOR) {
        Color left = actual;
        Color right = expected;
        return numbers_approx(left.r, right.r, tolerance) && numbers_approx(left.g, right.g, tolerance) &&
                numbers_approx(left.b, right.b, tolerance) && numbers_approx(left.a, right.a, tolerance);
    }
    if (actual.get_type() == Variant::RECT2 && expected.get_type() == Variant::RECT2) {
        Rect2 left = actual;
        Rect2 right = expected;
        return values_approx(left.position, right.position, tolerance) && values_approx(left.size, right.size, tolerance);
    }
    return values_equal(actual, expected);
}

}

void HegelTestCase::_bind_methods() {
    ClassDB::bind_method(D_METHOD("draw", "generator"), &HegelTestCase::draw);
    ClassDB::bind_method(D_METHOD("restore_error_output"), &HegelTestCase::restore_error_output);
    ClassDB::bind_method(D_METHOD("assume", "condition"), &HegelTestCase::assume);
    ClassDB::bind_method(D_METHOD("check", "condition", "message"), &HegelTestCase::check, DEFVAL("Check failed"));
    ClassDB::bind_method(D_METHOD("check_true", "condition", "message"), &HegelTestCase::check_true, DEFVAL("Expected true"));
    ClassDB::bind_method(D_METHOD("check_false", "condition", "message"), &HegelTestCase::check_false, DEFVAL("Expected false"));
    ClassDB::bind_method(D_METHOD("check_equal", "actual", "expected", "message"), &HegelTestCase::check_equal, DEFVAL(""));
    ClassDB::bind_method(D_METHOD("check_not_equal", "actual", "expected", "message"), &HegelTestCase::check_not_equal, DEFVAL(""));
    ClassDB::bind_method(D_METHOD("check_approx", "actual", "expected", "message", "tolerance"), &HegelTestCase::check_approx, DEFVAL(""), DEFVAL(0.00001));
    ClassDB::bind_method(D_METHOD("fail", "message"), &HegelTestCase::fail);
    ClassDB::bind_method(D_METHOD("note", "message"), &HegelTestCase::note);
    ClassDB::bind_method(D_METHOD("event", "label"), &HegelTestCase::event);
    ClassDB::bind_method(D_METHOD("event_value", "label", "value"), &HegelTestCase::event_value);
    ClassDB::bind_method(D_METHOD("target", "value", "label"), &HegelTestCase::target, DEFVAL(""));
    ClassDB::bind_method(D_METHOD("stateful", "machine", "step_count"), &HegelTestCase::stateful, DEFVAL(50));
    ClassDB::bind_method(D_METHOD("is_active"), &HegelTestCase::is_active);
    ClassDB::bind_method(D_METHOD("get_failure_message"), &HegelTestCase::get_failure_message);

    BIND_CONSTANT(ACTIVE);
    BIND_CONSTANT(INVALID);
    BIND_CONSTANT(OVERRUN);
    BIND_CONSTANT(RETRY);
    BIND_CONSTANT(FAILED);
    BIND_CONSTANT(ERROR);
}

HegelTestCase::~HegelTestCase() {
    restore_error_output();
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

void HegelTestCase::suppress_error_output() {
    Engine *engine = Engine::get_singleton();
    if (!engine || suppressed_errors) {
        return;
    }
    saved_print_errors = engine->is_printing_error_messages();
    engine->set_print_error_messages(false);
    suppressed_errors = true;
}

void HegelTestCase::restore_error_output() {
    if (!suppressed_errors) {
        return;
    }
    Engine *engine = Engine::get_singleton();
    if (engine) {
        engine->set_print_error_messages(saved_print_errors);
    }
    suppressed_errors = false;
}

Variant HegelTestCase::draw(const Ref<HegelGenerator> &generator) {
    Variant value;
    if (!draw_internal(generator, value)) {
        suppress_error_output();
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
        failure_origin = caller_location();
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
        bool different_types = actual.get_type() != expected.get_type();
        diagnostic = "Expected " + with_type(expected, different_types) + ", got " + with_type(actual, different_types);
    }
    return check(values_equal(actual, expected), diagnostic);
}

bool HegelTestCase::check_not_equal(const Variant &actual, const Variant &expected, const String &message) {
    String diagnostic = message;
    if (diagnostic.is_empty()) {
        bool different_types = actual.get_type() != expected.get_type();
        diagnostic = "Did not expect " + with_type(expected, different_types) + ", got " + with_type(actual, different_types);
    }
    return check(!values_equal(actual, expected), diagnostic);
}

bool HegelTestCase::check_approx(const Variant &actual, const Variant &expected, const String &message, double tolerance) {
    String diagnostic = message;
    if (diagnostic.is_empty()) {
        bool different_types = actual.get_type() != expected.get_type();
        diagnostic = "Expected " + with_type(expected, different_types) + ", got " + with_type(actual, different_types);
    }
    return check(values_approx(actual, expected, tolerance), diagnostic);
}

void HegelTestCase::capture_failure(const String &message, const String &origin) {
    if (state != ACTIVE) {
        return;
    }
    state = FAILED;
    failure_message = message;
    failure_origin = origin;
}

void HegelTestCase::usage_error(const String &message) {
    if (state == ACTIVE) {
        state = ERROR;
        failure_message = message;
    }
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

bool HegelTestCase::stateful(Object *machine, int64_t step_count) {
    if (!machine || step_count < 1) {
        usage_error("stateful requires a machine and a positive step count");
        return false;
    }

    Array rules;
    Array invariants;
    Array methods = machine->get_method_list();
    for (int i = 0; i < methods.size(); i++) {
        Dictionary method = methods[i];
        String method_name = method["name"];
        if (method_name.begins_with("rule_")) {
            rules.append(method_name);
        } else if (method_name.begins_with("invariant_")) {
            invariants.append(method_name);
        }
    }
    rules.sort();
    invariants.sort();
    if (rules.is_empty()) {
        usage_error("A stateful machine requires at least one rule_ method");
        return false;
    }

    hegel_state_machine_t *native = nullptr;
    hegel_result_t result = hegel_new_state_machine(context, test_case, 1, 1, step_count, &native);
    if (!handle_result(result)) {
        return false;
    }
    int64_t group = 0;
    for (int i = 0; i < rules.size(); i++) {
        String rule = rules[i];
        CharString bytes = rule.utf8();
        hegel_string_t label = {bytes.get_data(), static_cast<size_t>(bytes.length())};
        result = hegel_state_machine_add_rule(context, test_case, native, label, 1.0, &group, 1);
        if (!handle_result(result)) {
            hegel_state_machine_free(context, native);
            return false;
        }
    }
    for (int i = 0; i < invariants.size(); i++) {
        String invariant = invariants[i];
        CharString bytes = invariant.utf8();
        hegel_string_t label = {bytes.get_data(), static_cast<size_t>(bytes.length())};
        result = hegel_state_machine_add_invariant(context, test_case, native, label, false);
        if (!handle_result(result)) {
            hegel_state_machine_free(context, native);
            return false;
        }
    }
    int64_t concurrency = 0;
    if (!handle_result(hegel_state_machine_start(context, test_case, native, &concurrency))) {
        hegel_state_machine_free(context, native);
        return false;
    }

    auto invoke = [&](const String &method) {
        note(method);
        Variant returned = machine->call(method, Variant(this));
        if (returned.get_type() == Variant::BOOL && !bool(returned) && state == ACTIVE) {
            fail("Stateful method returned false: " + method);
        }
        return is_active();
    };
    for (int i = 0; i < invariants.size() && is_active(); i++) {
        invoke(invariants[i]);
    }

    static const uint64_t rule_label = HegelGenerator::label_from_name("hegel.stateful.rule");
    while (is_active()) {
        if (!handle_result(hegel_start_span(context, test_case, rule_label))) {
            break;
        }
        int64_t group_id = 0;
        int64_t level = 0;
        bool round_rejected = false;
        bool finished = !handle_result(hegel_state_machine_next_group(context, test_case, native, &group_id, &level)) ||
                group_id == HEGEL_STATE_MACHINE_DONE;
        if (!finished) {
            while (is_active()) {
                int64_t rule_index = 0;
                if (!handle_result(hegel_state_machine_next_rule(context, test_case, native, 0, &rule_index))) {
                    break;
                }
                if (rule_index == HEGEL_STATE_MACHINE_DONE) {
                    break;
                }
                invoke(rules[rule_index]);
                if (state == INVALID) {
                    if (!handle_result(hegel_state_machine_rule_rejected(context, test_case, native, 0))) {
                        break;
                    }
                    state = ACTIVE;
                    round_rejected = true;
                }
            }
        }
        if (!handle_result(hegel_stop_span(context, test_case, round_rejected))) {
            break;
        }
        if (finished || !is_active()) {
            break;
        }
        for (int i = 0; i < invariants.size() && is_active(); i++) {
            bool should_check = false;
            if (!handle_result(hegel_state_machine_should_check_invariant(context, test_case, native, i, &should_check))) {
                break;
            }
            if (should_check) {
                invoke(invariants[i]);
            }
        }
    }
    for (int i = 0; i < invariants.size() && is_active(); i++) {
        invoke(invariants[i]);
    }
    hegel_state_machine_free(context, native);
    return is_active();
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
