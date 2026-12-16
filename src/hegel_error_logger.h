#ifndef HEGEL_ERROR_LOGGER_H
#define HEGEL_ERROR_LOGGER_H

#include <godot_cpp/classes/logger.hpp>
#include <godot_cpp/classes/script_backtrace.hpp>

namespace godot {

class HegelTestCase;

class HegelErrorLogger : public Logger {
    GDCLASS(HegelErrorLogger, Logger)

    inline static HegelErrorLogger *active = nullptr;
    HegelErrorLogger *previous = nullptr;
    HegelTestCase *test_case = nullptr;

protected:
    static void _bind_methods();

public:
    class ParentScope {
        HegelErrorLogger *parent;

    public:
        ParentScope() {
            parent = active;
            active = nullptr;
        }
        ~ParentScope() {
            active = parent;
        }
    };

    void start(HegelTestCase *p_test_case);
    void stop();
    void _log_error(const String &p_function, const String &p_file, int32_t p_line,
            const String &p_code, const String &p_rationale, bool p_editor_notify,
            int32_t p_error_type, const TypedArray<Ref<ScriptBacktrace>> &p_script_backtraces) override;
    void _log_message(const String &p_message, bool p_error) override;
};

}

#endif
