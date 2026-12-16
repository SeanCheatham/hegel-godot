#ifndef HEGEL_RUN_H
#define HEGEL_RUN_H

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <hegel.h>

#include "hegel_error_logger.h"
#include "hegel_result.h"
#include "hegel_test_case.h"

namespace godot {

class HegelRun : public RefCounted {
    GDCLASS(HegelRun, RefCounted)

    hegel_context_t *context = nullptr;
    hegel_settings_t *settings = nullptr;
    hegel_run_t *run = nullptr;
    hegel_run_result_t *native_result = nullptr;
    hegel_test_case_t *raw_case = nullptr;
    Ref<HegelTestCase> current_case;
    Ref<HegelErrorLogger> logger;
    bool logger_installed = false;
    Ref<HegelResult> completed_result;
    String name;
    String replay;
    String internal_error;
    String binding_error;

protected:
    static void _bind_methods();

public:
    HegelRun();
    ~HegelRun();

    void start(const String &p_name, const Dictionary &options);
    Ref<HegelTestCase> next();
    void complete(const Ref<HegelTestCase> &test_case, const Variant &returned = Variant());
    Ref<HegelResult> finish();

private:
    void stop_logger();
    void fail(const String &message);
    Ref<HegelResult> read_result();
};

}

#endif
