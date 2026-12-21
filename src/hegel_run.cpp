#include "hegel_run.h"

#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace {

hegel_string_t borrowed(const CharString &string) {
    return {string.get_data(), static_cast<size_t>(string.length())};
}

String copied(const hegel_string_t *string) {
    return string ? String::utf8(string->data, string->len) : String();
}

String context_error(hegel_context_t *context) {
    hegel_string_t error = hegel_context_last_error(context);
    return copied(&error);
}

String engine_error(hegel_context_t *context, const String &operation) {
    String message = context_error(context);
    if (message.is_empty()) {
        return operation + String(" failed");
    }
    return operation + String(": ") + message;
}

Ref<HegelResult> make_error(const String &message) {
    Ref<HegelResult> result = memnew(HegelResult);
    result->set_result(HegelResult::ERROR, message, "", Array());
    return result;
}

void output_line(void *, const char *line, size_t length) {
    UtilityFunctions::print(String::utf8(line, length));
}

String setting_value(const Variant &value) {
    if (value.get_type() == Variant::BOOL) {
        return bool(value) ? "true" : "false";
    }
    if (value.get_type() == Variant::ARRAY) {
        Array values = value;
        PackedStringArray parts;
        for (int i = 0; i < values.size(); i++) {
            parts.append(String(values[i]));
        }
        return String(",").join(parts);
    }
    if (value.get_type() == Variant::PACKED_STRING_ARRAY) {
        PackedStringArray values = value;
        return String(",").join(values);
    }
    return value.stringify();
}

bool read_failure(hegel_context_t *context, hegel_failure_t *failure, Dictionary &out) {
    hegel_string_t origin = {};
    const hegel_string_t *blob = nullptr;
    const hegel_string_t *caveat = nullptr;
    const hegel_string_t *output = nullptr;
    const hegel_string_t *diagnostic = nullptr;
    if (hegel_failure_origin(context, failure, &origin) != HEGEL_OK ||
            hegel_failure_reproduction_blob(context, failure, &blob) != HEGEL_OK ||
            hegel_failure_caveat(context, failure, &caveat) != HEGEL_OK ||
            hegel_failure_output(context, failure, &output) != HEGEL_OK ||
            hegel_failure_diagnostic(context, failure, &diagnostic) != HEGEL_OK) {
        return false;
    }
    out["origin"] = String::utf8(origin.data, origin.len);
    out["blob"] = copied(blob);
    out["caveat"] = copied(caveat);
    out["output"] = copied(output);
    out["diagnostic"] = copied(diagnostic);
    return true;
}

}

void HegelRun::_bind_methods() {
    ClassDB::bind_method(D_METHOD("next"), &HegelRun::next);
    ClassDB::bind_method(D_METHOD("complete", "test_case", "returned"), &HegelRun::complete, DEFVAL(Variant()));
    ClassDB::bind_method(D_METHOD("finish"), &HegelRun::finish);
}

HegelRun::HegelRun() {
    context = hegel_context_new();
    logger = Ref<HegelErrorLogger>(memnew(HegelErrorLogger));
}

HegelRun::~HegelRun() {
    stop_logger();
    if (native_result) {
        hegel_run_result_free(context, native_result);
    }
    if (run) {
        hegel_run_free(context, run);
    }
    if (raw_case) {
        hegel_test_case_free(context, raw_case);
    }
    if (settings) {
        hegel_settings_free(context, settings);
    }
    hegel_context_free(context);
}

void HegelRun::fail(const String &message) {
    if (internal_error.is_empty()) {
        internal_error = message;
    }
}

void HegelRun::start(const String &p_name, const Dictionary &options) {
    name = p_name;
    if (name.is_empty()) {
        fail("A property name is required");
        return;
    }

    String profile = options.get("profile", "");
    hegel_result_t code;
    if (profile.is_empty()) {
        code = hegel_settings_new(context, &settings);
    } else {
        CharString bytes = profile.utf8();
        code = hegel_settings_new_for_profile(context, borrowed(bytes), &settings);
    }
    if (code != HEGEL_OK) {
        fail(engine_error(context, "Create settings"));
        return;
    }

    CharString name_bytes = name.utf8();
    hegel_string_t database_key = borrowed(name_bytes);
    code = hegel_settings_set_database_key(context, settings, &database_key);
    if (code != HEGEL_OK) {
        fail(engine_error(context, "Set database key"));
        return;
    }

    Array keys = options.keys();
    for (int i = 0; i < keys.size(); i++) {
        String key = keys[i];
        if (key == "profile" || key == "replay") {
            continue;
        }
        String value = setting_value(options[key]);
        if (key == "database" && value.is_empty()) {
            value = "disabled";
        }
        CharString key_bytes = key.utf8();
        CharString value_bytes = value.utf8();
        code = hegel_settings_set_from_string(context, settings, borrowed(key_bytes), borrowed(value_bytes));
        if (code != HEGEL_OK) {
            fail(engine_error(context, "Set option '" + key + "'"));
            return;
        }
    }

    replay = options.get("replay", "");
    if (replay.is_empty()) {
        code = hegel_run_start(context, settings, output_line, nullptr, &run);
    } else {
        CharString bytes = replay.utf8();
        code = hegel_run_start_blob(context, settings, borrowed(bytes), output_line, nullptr, &run);
    }
    if (code != HEGEL_OK) {
        fail(engine_error(context, "Start run"));
    }
}

Ref<HegelTestCase> HegelRun::next() {
    if (!internal_error.is_empty() || completed_result.is_valid()) {
        return Ref<HegelTestCase>();
    }
    if (raw_case) {
        fail("Complete the current test case before requesting another");
        return Ref<HegelTestCase>();
    }

    hegel_result_t code = hegel_next_test_case(context, run, &raw_case);
    if (code != HEGEL_OK) {
        fail(engine_error(context, "Get next test case"));
        return Ref<HegelTestCase>();
    }
    if (!raw_case) {
        return Ref<HegelTestCase>();
    }

    current_case = Ref<HegelTestCase>(memnew(HegelTestCase));
    current_case->initialize(context, raw_case);
    OS::get_singleton()->add_logger(logger);
    logger_installed = true;
    logger->start(current_case.ptr());
    return current_case;
}

void HegelRun::stop_logger() {
    if (logger_installed && logger.is_valid()) {
        logger->stop();
        OS::get_singleton()->remove_logger(logger);
        logger_installed = false;
    }
}

void HegelRun::complete(const Ref<HegelTestCase> &test_case, const Variant &returned) {
    if (!internal_error.is_empty()) {
        return;
    }
    if (!raw_case || test_case != current_case) {
        fail("The completed test case is not the current test case");
        return;
    }
    if (current_case->is_active() && returned.get_type() == Variant::BOOL && !bool(returned)) {
        current_case->fail("Property returned false");
    }
    if (current_case->get_state() == HegelTestCase::ERROR && binding_error.is_empty()) {
        binding_error = current_case->get_failure_message();
    }
    current_case->restore_error_output();
    stop_logger();

    hegel_status_t status = HEGEL_STATUS_VALID;
    if (current_case->get_state() == HegelTestCase::INVALID) {
        status = HEGEL_STATUS_INVALID;
    } else if (current_case->get_state() == HegelTestCase::OVERRUN) {
        status = HEGEL_STATUS_OVERRUN;
    } else if (current_case->get_state() == HegelTestCase::FAILED || current_case->get_state() == HegelTestCase::ERROR) {
        status = HEGEL_STATUS_INTERESTING;
    }

    String message = current_case->get_failure_message();
    String origin_text = current_case->get_failure_origin().is_empty() ? name : current_case->get_failure_origin();
    String detail_text = message.is_empty() ? String("Check failed") : message;
    String summary_text = detail_text;
    int split = summary_text.find("\n");
    if (split >= 0) {
        summary_text = summary_text.substr(0, split);
        summary_text = summary_text.is_empty() ? String("Check failed") : summary_text + " \u2026";
    }
    if (!origin_text.is_empty()) {
        summary_text = origin_text + ": " + summary_text;
    }
    CharString origin_bytes = origin_text.utf8();
    CharString summary_bytes = summary_text.utf8();
    CharString detail_bytes = detail_text.utf8();
    hegel_string_t origin_string = borrowed(origin_bytes);
    hegel_string_t summary_string = borrowed(summary_bytes);
    hegel_string_t detail_string = borrowed(detail_bytes);
    const hegel_string_t *origin = status == HEGEL_STATUS_INTERESTING ? &origin_string : nullptr;
    const hegel_string_t *summary = status == HEGEL_STATUS_INTERESTING && current_case->should_capture_output() ? &summary_string : nullptr;
    const hegel_string_t *detail = status == HEGEL_STATUS_INTERESTING && current_case->should_capture_detail() ? &detail_string : nullptr;
    hegel_result_t code = hegel_mark_complete(context, raw_case, status, origin, summary, detail);
    if (code != HEGEL_OK) {
        fail(engine_error(context, "Complete test case"));
    }
    hegel_test_case_free(context, raw_case);
    raw_case = nullptr;
    current_case.unref();
}

Ref<HegelResult> HegelRun::finish() {
    if (completed_result.is_valid()) {
        return completed_result;
    }
    if (raw_case) {
        return make_error("Complete the current test case before finishing the run");
    }
    if (!internal_error.is_empty()) {
        completed_result = make_error(internal_error);
        return completed_result;
    }
    completed_result = read_result();
    return completed_result;
}

Ref<HegelResult> HegelRun::read_result() {
    hegel_result_t code = hegel_run_result(context, run, &native_result);
    if (code != HEGEL_OK) {
        return make_error(engine_error(context, "Read run result"));
    }
    hegel_run_status_t native_status = HEGEL_RUN_STATUS_ERROR;
    code = hegel_run_result_status(context, native_result, &native_status);
    if (code != HEGEL_OK) {
        return make_error(engine_error(context, "Read run status"));
    }

    Array failures;
    String output;
    String message;
    int result_status = static_cast<int>(native_status);
    if (native_status == HEGEL_RUN_STATUS_PASSED) {
        message = "Property passed";
    } else if (native_status == HEGEL_RUN_STATUS_ERROR) {
        const hegel_string_t *error = nullptr;
        if (hegel_run_result_error(context, native_result, &error) != HEGEL_OK) {
            return make_error(engine_error(context, "Read run error"));
        }
        message = copied(error);
    } else {
        size_t count = 0;
        if (hegel_run_result_failure_count(context, native_result, &count) != HEGEL_OK) {
            return make_error(engine_error(context, "Read failure count"));
        }
        message = "Property failed with " + String::num_int64(count) + " distinct failure(s)";
        for (size_t i = 0; i < count; i++) {
            hegel_failure_t *failure = nullptr;
            if (hegel_run_result_failure(context, native_result, i, &failure) != HEGEL_OK) {
                return make_error(engine_error(context, "Read failure"));
            }
            Dictionary data;
            bool read = read_failure(context, failure, data);
            hegel_failure_free(context, failure);
            if (!read) {
                return make_error(engine_error(context, "Read failure data"));
            }
            failures.append(data);
            if (!output.is_empty()) {
                output += "\n\n";
            }
            String origin = data["origin"];
            if (!origin.is_empty()) {
                output += origin + "\n";
            }
            output += String(data["output"]);
            String diagnostic = data["diagnostic"];
            if (!diagnostic.is_empty()) {
                output += (output.is_empty() ? String() : String("\n")) + diagnostic;
            }
        }
    }

    if (!replay.is_empty() && native_status == HEGEL_RUN_STATUS_PASSED) {
        result_status = HegelResult::ERROR;
        message = "The reproduction blob did not reproduce a failure";
    }
    if (!binding_error.is_empty()) {
        result_status = HegelResult::ERROR;
        message = binding_error;
    }

    if (native_status == HEGEL_RUN_STATUS_FAILED) {
        UtilityFunctions::print("Hegel failure: " + name);
        if (!output.is_empty()) {
            UtilityFunctions::print(output);
        }
        bool print_blob = true;
        hegel_settings_get_print_blob(context, settings, &print_blob);
        if (print_blob) {
            for (int i = 0; i < failures.size(); i++) {
                String blob = Dictionary(failures[i]).get("blob", "");
                if (!blob.is_empty()) {
                    UtilityFunctions::print("Reproduce with --filter=" + name + " --replay=" + blob);
                }
            }
        }
    }

    Ref<HegelResult> result = memnew(HegelResult);
    result->set_result(result_status, message, output, failures);
    return result;
}
