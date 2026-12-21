#ifndef HEGEL_TEST_CASE_H
#define HEGEL_TEST_CASE_H

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <hegel.h>

namespace godot {

class HegelGenerator;

class HegelTestCase : public RefCounted {
    GDCLASS(HegelTestCase, RefCounted)

    friend class HegelGenerator;

public:
    enum State {
        ACTIVE,
        INVALID,
        OVERRUN,
        RETRY,
        FAILED,
        ERROR,
    };

private:
    hegel_context_t *context = nullptr;
    hegel_test_case_t *test_case = nullptr;
    State state = ACTIVE;
    int recursion_retry = 0;
    bool wants_output = false;
    bool wants_detail = false;
    String failure_message;
    String failure_origin;
    int draw_count = 0;
    bool saved_print_errors = true;
    bool suppressed_errors = false;

    void suppress_error_output();

protected:
    static void _bind_methods();

public:
    ~HegelTestCase();
    void initialize(hegel_context_t *p_context, hegel_test_case_t *p_test_case);
    bool handle_result(hegel_result_t result);
    bool draw_internal(const Ref<HegelGenerator> &generator, Variant &out);
    void reject();
    String last_error() const;

    Variant draw(const Ref<HegelGenerator> &generator);
    void restore_error_output();
    bool assume(bool condition);
    bool check(bool condition, const String &message = "Check failed");
    bool check_true(bool condition, const String &message = "Expected true");
    bool check_false(bool condition, const String &message = "Expected false");
    bool check_equal(const Variant &actual, const Variant &expected, const String &message = "");
    bool check_not_equal(const Variant &actual, const Variant &expected, const String &message = "");
    bool check_approx(const Variant &actual, const Variant &expected, const String &message = "", double tolerance = 0.00001);
    void capture_failure(const String &message, const String &origin);
    void usage_error(const String &message);
    void fail(const String &message);
    void note(const String &message);
    void event(const String &label);
    void event_value(const String &label, double value);
    void target(double value, const String &label = "");
    bool stateful(Object *machine, int64_t step_count = 50);
    bool is_active() const;
    State get_state() const;
    String get_failure_message() const;
    String get_failure_origin() const;
    bool should_capture_output() const;
    bool should_capture_detail() const;
};

}

#endif
