#include "hegel_api.h"

#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/error_macros.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <cmath>
#include <hegel.h>

#include "hegel_error_logger.h"
#include "hegel_test_case.h"

using namespace godot;

namespace {

struct EngineState {
    hegel_context_t *context = hegel_context_new();
    hegel_settings_t *settings = nullptr;
    hegel_run_t *run = nullptr;
    hegel_run_result_t *result = nullptr;

    ~EngineState() {
        if (result) {
            hegel_run_result_free(context, result);
        }
        if (run) {
            hegel_run_free(context, run);
        }
        if (settings) {
            hegel_settings_free(context, settings);
        }
        hegel_context_free(context);
    }
};

hegel_string_t borrowed(const CharString &string) {
    return {string.get_data(), static_cast<size_t>(string.length())};
}

String copied(const hegel_string_t *string) {
    return string ? String::utf8(string->data, string->len) : String();
}

String context_error(EngineState &state) {
    hegel_string_t error = hegel_context_last_error(state.context);
    return copied(&error);
}

Ref<HegelResult> error_result(const String &message) {
    Ref<HegelResult> result = memnew(HegelResult);
    result->set_result(HegelResult::ERROR, message, "", Array());
    return result;
}

Ref<HegelResult> engine_error(EngineState &state, const String &operation) {
    String message = context_error(state);
    if (message.is_empty()) {
        message = operation + String(" failed");
    } else {
        message = operation + String(": ") + message;
    }
    return error_result(message);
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

bool apply_setting(EngineState &state, const String &key, const Variant &value) {
    String text = setting_value(value);
    if (key == "database" && text.is_empty()) {
        text = "disabled";
    }
    CharString key_bytes = key.utf8();
    CharString value_bytes = text.utf8();
    return hegel_settings_set_from_string(state.context, state.settings,
                   borrowed(key_bytes), borrowed(value_bytes)) == HEGEL_OK;
}

bool read_failure(EngineState &state, hegel_failure_t *failure, Dictionary &out) {
    hegel_string_t origin = {};
    const hegel_string_t *blob = nullptr;
    const hegel_string_t *caveat = nullptr;
    const hegel_string_t *output = nullptr;
    const hegel_string_t *diagnostic = nullptr;
    if (hegel_failure_origin(state.context, failure, &origin) != HEGEL_OK ||
            hegel_failure_reproduction_blob(state.context, failure, &blob) != HEGEL_OK ||
            hegel_failure_caveat(state.context, failure, &caveat) != HEGEL_OK ||
            hegel_failure_output(state.context, failure, &output) != HEGEL_OK ||
            hegel_failure_diagnostic(state.context, failure, &diagnostic) != HEGEL_OK) {
        return false;
    }
    out["origin"] = String::utf8(origin.data, origin.len);
    out["blob"] = copied(blob);
    out["caveat"] = copied(caveat);
    out["output"] = copied(output);
    out["diagnostic"] = copied(diagnostic);
    return true;
}

bool valid_sizes(int64_t minimum, int64_t maximum) {
    ERR_FAIL_COND_V_MSG(minimum < 0, false, "min_size must be non-negative");
    ERR_FAIL_COND_V_MSG(maximum < minimum, false, "max_size must be greater than or equal to min_size");
    return true;
}

Ref<HegelGenerator> single_child(HegelGenerator::Kind kind, const String &label, const Ref<HegelGenerator> &source) {
    ERR_FAIL_COND_V_MSG(source.is_null(), Ref<HegelGenerator>(), "A source generator is required");
    Ref<HegelGenerator> generator = HegelGenerator::create(kind, label);
    Array children;
    children.append(source);
    generator->set_children(children);
    return generator;
}

}

void Hegel::_bind_methods() {
    ClassDB::bind_static_method("Hegel", D_METHOD("run", "name", "body", "options"), &Hegel::run, DEFVAL(Dictionary()));
    ClassDB::bind_static_method("Hegel", D_METHOD("version"), &Hegel::version);
    ClassDB::bind_static_method("Hegel", D_METHOD("integers", "minimum", "maximum"), &Hegel::integers, DEFVAL(INT64_MIN), DEFVAL(INT64_MAX));
    ClassDB::bind_static_method("Hegel", D_METHOD("floats", "minimum", "maximum", "allow_nan", "allow_infinity", "exclude_min", "exclude_max"), &Hegel::floats,
            DEFVAL(-INFINITY), DEFVAL(INFINITY), DEFVAL(false), DEFVAL(false), DEFVAL(false), DEFVAL(false));
    ClassDB::bind_static_method("Hegel", D_METHOD("booleans", "probability"), &Hegel::booleans, DEFVAL(0.5));
    ClassDB::bind_static_method("Hegel", D_METHOD("text", "min_size", "max_size", "alphabet"), &Hegel::text, DEFVAL(0), DEFVAL(100), DEFVAL(""));
    ClassDB::bind_static_method("Hegel", D_METHOD("binary", "min_size", "max_size"), &Hegel::binary, DEFVAL(0), DEFVAL(100));
    ClassDB::bind_static_method("Hegel", D_METHOD("sampled_from", "values"), &Hegel::sampled_from);
    ClassDB::bind_static_method("Hegel", D_METHOD("just", "value"), &Hegel::just);
    ClassDB::bind_static_method("Hegel", D_METHOD("arrays", "elements", "min_size", "max_size"), &Hegel::arrays, DEFVAL(0), DEFVAL(100));
    ClassDB::bind_static_method("Hegel", D_METHOD("dictionaries", "keys", "values", "min_size", "max_size"), &Hegel::dictionaries, DEFVAL(0), DEFVAL(100));
    ClassDB::bind_static_method("Hegel", D_METHOD("optional", "source", "probability"), &Hegel::optional, DEFVAL(0.5));
    ClassDB::bind_static_method("Hegel", D_METHOD("one_of", "generators"), &Hegel::one_of);
    ClassDB::bind_static_method("Hegel", D_METHOD("map", "source", "function"), &Hegel::map);
    ClassDB::bind_static_method("Hegel", D_METHOD("filter", "source", "predicate"), &Hegel::filter);
    ClassDB::bind_static_method("Hegel", D_METHOD("composite", "function"), &Hegel::composite);
    ClassDB::bind_static_method("Hegel", D_METHOD("vector2", "components"), &Hegel::vector2);
    ClassDB::bind_static_method("Hegel", D_METHOD("vector3", "components"), &Hegel::vector3);
    ClassDB::bind_static_method("Hegel", D_METHOD("color", "components"), &Hegel::color);
}

String Hegel::version() {
    EngineState state;
    hegel_string_t version = {};
    if (hegel_version(state.context, &version) != HEGEL_OK) {
        return "";
    }
    return String::utf8(version.data, version.len);
}

Ref<HegelResult> Hegel::run(const String &name, const Callable &body, const Dictionary &options) {
    HegelErrorLogger::ParentScope parent_scope;
    ERR_FAIL_COND_V_MSG(name.is_empty(), error_result("A property name is required"), "A property name is required");
    ERR_FAIL_COND_V_MSG(!body.is_valid(), error_result("A valid property Callable is required"), "A valid property Callable is required");

    EngineState state;
    String profile = options.get("profile", "");
    hegel_result_t code;
    if (profile.is_empty()) {
        code = hegel_settings_new(state.context, &state.settings);
    } else {
        CharString bytes = profile.utf8();
        code = hegel_settings_new_for_profile(state.context, borrowed(bytes), &state.settings);
    }
    if (code != HEGEL_OK) {
        return engine_error(state, "Create settings");
    }

    CharString name_bytes = name.utf8();
    hegel_string_t database_key = borrowed(name_bytes);
    code = hegel_settings_set_database_key(state.context, state.settings, &database_key);
    if (code != HEGEL_OK) {
        return engine_error(state, "Set database key");
    }

    Array keys = options.keys();
    for (int i = 0; i < keys.size(); i++) {
        String key = keys[i];
        if (key == "profile" || key == "replay") {
            continue;
        }
        if (!apply_setting(state, key, options[key])) {
            return engine_error(state, "Set option '" + key + "'");
        }
    }

    String replay = options.get("replay", "");
    if (replay.is_empty()) {
        code = hegel_run_start(state.context, state.settings, output_line, nullptr, &state.run);
    } else {
        CharString bytes = replay.utf8();
        code = hegel_run_start_blob(state.context, state.settings, borrowed(bytes), output_line, nullptr, &state.run);
    }
    if (code != HEGEL_OK) {
        return engine_error(state, "Start run");
    }

    String binding_error;
    while (true) {
        hegel_test_case_t *raw_case = nullptr;
        code = hegel_next_test_case(state.context, state.run, &raw_case);
        if (code != HEGEL_OK) {
            return engine_error(state, "Get next test case");
        }
        if (!raw_case) {
            break;
        }

        Ref<HegelTestCase> tc = memnew(HegelTestCase);
        tc->initialize(state.context, raw_case);
        Variant returned;
        Ref<HegelErrorLogger> logger = memnew(HegelErrorLogger);
        OS::get_singleton()->add_logger(logger);
        logger->start(tc.ptr());
        if (tc->is_active()) {
            returned = body.call(tc);
        }
        logger->stop();
        OS::get_singleton()->remove_logger(logger);
        if (tc->is_active() && returned.get_type() == Variant::BOOL && !bool(returned)) {
            tc->fail("Property returned false");
        }
        if (tc->get_state() == HegelTestCase::ERROR && binding_error.is_empty()) {
            binding_error = tc->get_failure_message();
        }

        hegel_status_t status = HEGEL_STATUS_VALID;
        if (tc->get_state() == HegelTestCase::INVALID) {
            status = HEGEL_STATUS_INVALID;
        } else if (tc->get_state() == HegelTestCase::OVERRUN) {
            status = HEGEL_STATUS_OVERRUN;
        } else if (tc->get_state() == HegelTestCase::FAILED || tc->get_state() == HegelTestCase::ERROR) {
            status = HEGEL_STATUS_INTERESTING;
        }

        String message = tc->get_failure_message();
        CharString summary_bytes = tc->should_capture_output() ? message.utf8() : CharString();
        CharString detail_bytes = tc->should_capture_detail() ? message.utf8() : CharString();
        String origin_text = tc->get_failure_origin().is_empty() ? name : tc->get_failure_origin();
        CharString origin_bytes = origin_text.utf8();
        hegel_string_t origin_string = borrowed(origin_bytes);
        hegel_string_t summary_string = borrowed(summary_bytes);
        hegel_string_t detail_string = borrowed(detail_bytes);
        const hegel_string_t *origin = status == HEGEL_STATUS_INTERESTING ? &origin_string : nullptr;
        const hegel_string_t *summary = status == HEGEL_STATUS_INTERESTING && tc->should_capture_output() ? &summary_string : nullptr;
        const hegel_string_t *detail = status == HEGEL_STATUS_INTERESTING && tc->should_capture_detail() ? &detail_string : nullptr;
        code = hegel_mark_complete(state.context, raw_case, status, origin, summary, detail);
        hegel_test_case_free(state.context, raw_case);
        if (code != HEGEL_OK) {
            return engine_error(state, "Complete test case");
        }
    }

    code = hegel_run_result(state.context, state.run, &state.result);
    if (code != HEGEL_OK) {
        return engine_error(state, "Read run result");
    }
    hegel_run_status_t native_status = HEGEL_RUN_STATUS_ERROR;
    code = hegel_run_result_status(state.context, state.result, &native_status);
    if (code != HEGEL_OK) {
        return engine_error(state, "Read run status");
    }

    Array failures;
    String output;
    String message;
    int result_status = static_cast<int>(native_status);
    if (native_status == HEGEL_RUN_STATUS_PASSED) {
        message = "Property passed";
    } else if (native_status == HEGEL_RUN_STATUS_ERROR) {
        const hegel_string_t *error = nullptr;
        if (hegel_run_result_error(state.context, state.result, &error) != HEGEL_OK) {
            return engine_error(state, "Read run error");
        }
        message = copied(error);
    } else {
        size_t count = 0;
        if (hegel_run_result_failure_count(state.context, state.result, &count) != HEGEL_OK) {
            return engine_error(state, "Read failure count");
        }
        message = "Property failed with " + String::num_int64(count) + " distinct failure(s)";
        for (size_t i = 0; i < count; i++) {
            hegel_failure_t *failure = nullptr;
            if (hegel_run_result_failure(state.context, state.result, i, &failure) != HEGEL_OK) {
                return engine_error(state, "Read failure");
            }
            Dictionary data;
            bool read = read_failure(state, failure, data);
            hegel_failure_free(state.context, failure);
            if (!read) {
                return engine_error(state, "Read failure data");
            }
            failures.append(data);
            if (!output.is_empty()) {
                output += "\n\n";
            }
            output += String(data["output"]);
            String diagnostic = data["diagnostic"];
            if (!diagnostic.is_empty()) {
                output += (output.is_empty() ? "" : "\n") + diagnostic;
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
        hegel_settings_get_print_blob(state.context, state.settings, &print_blob);
        if (print_blob) {
            for (int i = 0; i < failures.size(); i++) {
                String blob = Dictionary(failures[i]).get("blob", "");
                if (!blob.is_empty()) {
                    UtilityFunctions::print("Reproduce with --replay=" + blob);
                }
            }
        }
    }

    Ref<HegelResult> result = memnew(HegelResult);
    result->set_result(result_status, message, output, failures);
    return result;
}

Ref<HegelGenerator> Hegel::integers(int64_t minimum, int64_t maximum) {
    ERR_FAIL_COND_V_MSG(minimum > maximum, Ref<HegelGenerator>(), "maximum must be greater than or equal to minimum");
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::INTEGER, "hegel.integers");
    generator->set_integer_bounds(minimum, maximum);
    return generator;
}

Ref<HegelGenerator> Hegel::floats(double minimum, double maximum, bool allow_nan, bool allow_infinity, bool exclude_min, bool exclude_max) {
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::FLOAT, "hegel.floats");
    generator->set_float_bounds(minimum, maximum, allow_nan, allow_infinity, exclude_min, exclude_max);
    return generator;
}

Ref<HegelGenerator> Hegel::booleans(double probability) {
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::BOOLEAN, "hegel.booleans");
    generator->set_probability(probability);
    return generator;
}

Ref<HegelGenerator> Hegel::text(int64_t min_size, int64_t max_size, const String &alphabet) {
    ERR_FAIL_COND_V(!valid_sizes(min_size, max_size), Ref<HegelGenerator>());
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::TEXT, "hegel.text");
    generator->set_size_bounds(min_size, max_size);
    generator->set_text(alphabet);
    return generator;
}

Ref<HegelGenerator> Hegel::binary(int64_t min_size, int64_t max_size) {
    ERR_FAIL_COND_V(!valid_sizes(min_size, max_size), Ref<HegelGenerator>());
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::BINARY, "hegel.binary");
    generator->set_size_bounds(min_size, max_size);
    return generator;
}

Ref<HegelGenerator> Hegel::sampled_from(const Array &values) {
    ERR_FAIL_COND_V_MSG(values.is_empty(), Ref<HegelGenerator>(), "sampled_from requires at least one value");
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::SAMPLED, "hegel.sampled_from");
    generator->set_values(values);
    return generator;
}

Ref<HegelGenerator> Hegel::just(const Variant &value) {
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::CONSTANT, "hegel.just");
    generator->set_constant(value);
    return generator;
}

Ref<HegelGenerator> Hegel::arrays(const Ref<HegelGenerator> &elements, int64_t min_size, int64_t max_size) {
    ERR_FAIL_COND_V(!valid_sizes(min_size, max_size), Ref<HegelGenerator>());
    Ref<HegelGenerator> generator = single_child(HegelGenerator::ARRAY, "hegel.lists", elements);
    if (generator.is_valid()) {
        generator->set_size_bounds(min_size, max_size);
    }
    return generator;
}

Ref<HegelGenerator> Hegel::dictionaries(const Ref<HegelGenerator> &keys, const Ref<HegelGenerator> &values, int64_t min_size, int64_t max_size) {
    ERR_FAIL_COND_V(!valid_sizes(min_size, max_size), Ref<HegelGenerator>());
    ERR_FAIL_COND_V_MSG(keys.is_null() || values.is_null(), Ref<HegelGenerator>(), "Key and value generators are required");
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::DICTIONARY, "hegel.dicts");
    Array children;
    children.append(keys);
    children.append(values);
    generator->set_children(children);
    generator->set_size_bounds(min_size, max_size);
    return generator;
}

Ref<HegelGenerator> Hegel::optional(const Ref<HegelGenerator> &source, double probability) {
    Ref<HegelGenerator> generator = single_child(HegelGenerator::OPTIONAL, "hegel.optional", source);
    if (generator.is_valid()) {
        generator->set_probability(probability);
    }
    return generator;
}

Ref<HegelGenerator> Hegel::one_of(const Array &generators) {
    ERR_FAIL_COND_V_MSG(generators.is_empty(), Ref<HegelGenerator>(), "one_of requires at least one generator");
    for (int i = 0; i < generators.size(); i++) {
        Ref<HegelGenerator> child = generators[i];
        ERR_FAIL_COND_V_MSG(child.is_null(), Ref<HegelGenerator>(), "one_of accepts only generators");
    }
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::ONE_OF, "hegel.one_of");
    generator->set_children(generators);
    return generator;
}

Ref<HegelGenerator> Hegel::map(const Ref<HegelGenerator> &source, const Callable &function) {
    ERR_FAIL_COND_V_MSG(!function.is_valid(), Ref<HegelGenerator>(), "A valid map Callable is required");
    Ref<HegelGenerator> generator = single_child(HegelGenerator::MAP, "hegel.map", source);
    if (generator.is_valid()) {
        generator->set_function(function);
    }
    return generator;
}

Ref<HegelGenerator> Hegel::filter(const Ref<HegelGenerator> &source, const Callable &predicate) {
    ERR_FAIL_COND_V_MSG(!predicate.is_valid(), Ref<HegelGenerator>(), "A valid filter Callable is required");
    Ref<HegelGenerator> generator = single_child(HegelGenerator::FILTER, "hegel.filter", source);
    if (generator.is_valid()) {
        generator->set_function(predicate);
    }
    return generator;
}

Ref<HegelGenerator> Hegel::composite(const Callable &function) {
    ERR_FAIL_COND_V_MSG(!function.is_valid(), Ref<HegelGenerator>(), "A valid composite Callable is required");
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::COMPOSITE, "hegel.composite");
    generator->set_function(function);
    return generator;
}

Ref<HegelGenerator> Hegel::vector2(const Ref<HegelGenerator> &components) {
    return single_child(HegelGenerator::VECTOR2, "hegel.vector2", components);
}

Ref<HegelGenerator> Hegel::vector3(const Ref<HegelGenerator> &components) {
    return single_child(HegelGenerator::VECTOR3, "hegel.vector3", components);
}

Ref<HegelGenerator> Hegel::color(const Ref<HegelGenerator> &components) {
    return single_child(HegelGenerator::COLOR, "hegel.color", components);
}
