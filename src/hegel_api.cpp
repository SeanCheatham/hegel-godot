#include "hegel_api.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/error_macros.hpp>
#include <godot_cpp/variant/char_string.hpp>

#include <cmath>
#include <cstdint>
#include <hegel.h>

#include "hegel_error_logger.h"
#include "hegel_run.h"
#include "hegel_test_case.h"

using namespace godot;

namespace {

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
    ClassDB::bind_static_method("Hegel", D_METHOD("start", "name", "options"), &Hegel::start, DEFVAL(Dictionary()));
    ClassDB::bind_static_method("Hegel", D_METHOD("version"), &Hegel::version);
    ClassDB::bind_static_method("Hegel", D_METHOD("engine_version"), &Hegel::engine_version);
    ClassDB::bind_static_method("Hegel", D_METHOD("integers", "minimum", "maximum"), &Hegel::integers, DEFVAL(INT32_MIN), DEFVAL(INT32_MAX));
    ClassDB::bind_static_method("Hegel", D_METHOD("floats", "minimum", "maximum", "allow_nan", "allow_infinity", "exclude_min", "exclude_max"), &Hegel::floats,
            DEFVAL(-INFINITY), DEFVAL(INFINITY), DEFVAL(false), DEFVAL(false), DEFVAL(false), DEFVAL(false));
    ClassDB::bind_static_method("Hegel", D_METHOD("booleans", "probability"), &Hegel::booleans, DEFVAL(0.5));
    ClassDB::bind_static_method("Hegel", D_METHOD("text", "min_size", "max_size", "alphabet"), &Hegel::text, DEFVAL(0), DEFVAL(100), DEFVAL(""));
    ClassDB::bind_static_method("Hegel", D_METHOD("binary", "min_size", "max_size"), &Hegel::binary, DEFVAL(0), DEFVAL(100));
    ClassDB::bind_static_method("Hegel", D_METHOD("sampled_from", "values"), &Hegel::sampled_from);
    ClassDB::bind_static_method("Hegel", D_METHOD("just", "value"), &Hegel::just);
    ClassDB::bind_static_method("Hegel", D_METHOD("arrays", "elements", "min_size", "max_size"), &Hegel::arrays, DEFVAL(0), DEFVAL(100));
    ClassDB::bind_static_method("Hegel", D_METHOD("unique_arrays", "elements", "min_size", "max_size", "key"), &Hegel::unique_arrays, DEFVAL(0), DEFVAL(100), DEFVAL(Callable()));
    ClassDB::bind_static_method("Hegel", D_METHOD("dictionaries", "keys", "values", "min_size", "max_size"), &Hegel::dictionaries, DEFVAL(0), DEFVAL(100));
    ClassDB::bind_static_method("Hegel", D_METHOD("optional", "source", "probability"), &Hegel::optional, DEFVAL(0.5));
    ClassDB::bind_static_method("Hegel", D_METHOD("one_of", "generators"), &Hegel::one_of);
    ClassDB::bind_static_method("Hegel", D_METHOD("map", "source", "function"), &Hegel::map);
    ClassDB::bind_static_method("Hegel", D_METHOD("flat_map", "source", "function"), &Hegel::flat_map);
    ClassDB::bind_static_method("Hegel", D_METHOD("filter", "source", "predicate"), &Hegel::filter);
    ClassDB::bind_static_method("Hegel", D_METHOD("composite", "function"), &Hegel::composite);
    ClassDB::bind_static_method("Hegel", D_METHOD("vector2", "components"), &Hegel::vector2);
    ClassDB::bind_static_method("Hegel", D_METHOD("vector3", "components"), &Hegel::vector3);
    ClassDB::bind_static_method("Hegel", D_METHOD("vector2i", "components"), &Hegel::vector2i);
    ClassDB::bind_static_method("Hegel", D_METHOD("vector3i", "components"), &Hegel::vector3i);
    ClassDB::bind_static_method("Hegel", D_METHOD("rect2", "position", "size"), &Hegel::rect2);
    ClassDB::bind_static_method("Hegel", D_METHOD("color", "components"), &Hegel::color);
    ClassDB::bind_static_method("Hegel", D_METHOD("string_name", "min_size", "max_size", "alphabet"), &Hegel::string_name, DEFVAL(0), DEFVAL(100), DEFVAL(""));
    ClassDB::bind_static_method("Hegel", D_METHOD("packed_int32_arrays", "elements", "min_size", "max_size"), &Hegel::packed_int32_arrays, DEFVAL(0), DEFVAL(100));
    ClassDB::bind_static_method("Hegel", D_METHOD("packed_int64_arrays", "elements", "min_size", "max_size"), &Hegel::packed_int64_arrays, DEFVAL(0), DEFVAL(100));
    ClassDB::bind_static_method("Hegel", D_METHOD("packed_float32_arrays", "elements", "min_size", "max_size"), &Hegel::packed_float32_arrays, DEFVAL(0), DEFVAL(100));
    ClassDB::bind_static_method("Hegel", D_METHOD("packed_float64_arrays", "elements", "min_size", "max_size"), &Hegel::packed_float64_arrays, DEFVAL(0), DEFVAL(100));
    ClassDB::bind_static_method("Hegel", D_METHOD("packed_string_arrays", "elements", "min_size", "max_size"), &Hegel::packed_string_arrays, DEFVAL(0), DEFVAL(100));
    ClassDB::bind_static_method("Hegel", D_METHOD("packed_vector2_arrays", "elements", "min_size", "max_size"), &Hegel::packed_vector2_arrays, DEFVAL(0), DEFVAL(100));
    ClassDB::bind_static_method("Hegel", D_METHOD("packed_vector3_arrays", "elements", "min_size", "max_size"), &Hegel::packed_vector3_arrays, DEFVAL(0), DEFVAL(100));
    ClassDB::bind_static_method("Hegel", D_METHOD("packed_color_arrays", "elements", "min_size", "max_size"), &Hegel::packed_color_arrays, DEFVAL(0), DEFVAL(100));
    ClassDB::bind_static_method("Hegel", D_METHOD("from_regex", "pattern", "fullmatch"), &Hegel::from_regex, DEFVAL(true));
    ClassDB::bind_static_method("Hegel", D_METHOD("emails"), &Hegel::emails);
    ClassDB::bind_static_method("Hegel", D_METHOD("urls"), &Hegel::urls);
    ClassDB::bind_static_method("Hegel", D_METHOD("domains", "max_length"), &Hegel::domains, DEFVAL(255));
    ClassDB::bind_static_method("Hegel", D_METHOD("ip_addresses", "version"), &Hegel::ip_addresses, DEFVAL(0));
    ClassDB::bind_static_method("Hegel", D_METHOD("uuids", "version"), &Hegel::uuids, DEFVAL(0));
    ClassDB::bind_static_method("Hegel", D_METHOD("dates", "minimum", "maximum"), &Hegel::dates, DEFVAL(Dictionary()), DEFVAL(Dictionary()));
    ClassDB::bind_static_method("Hegel", D_METHOD("times", "minimum", "maximum", "precision"), &Hegel::times, DEFVAL(Dictionary()), DEFVAL(Dictionary()), DEFVAL(3));
    ClassDB::bind_static_method("Hegel", D_METHOD("datetimes", "minimum", "maximum", "precision"), &Hegel::datetimes, DEFVAL(Dictionary()), DEFVAL(Dictionary()), DEFVAL(3));
    ClassDB::bind_static_method("Hegel", D_METHOD("recursive", "leaf", "branch", "max_depth", "max_leaves"), &Hegel::recursive, DEFVAL(32), DEFVAL(100));
}

String Hegel::version() {
#ifdef HEGEL_GODOT_VERSION
    return HEGEL_GODOT_VERSION;
#else
    return "0.1.3";
#endif
}

String Hegel::engine_version() {
    hegel_context_t *context = hegel_context_new();
    hegel_string_t version = {};
    String result;
    if (hegel_version(context, &version) == HEGEL_OK) {
        result = String::utf8(version.data, version.len);
    }
    hegel_context_free(context);
    return result;
}

Ref<HegelResult> Hegel::run(const String &name, const Callable &body, const Dictionary &options) {
    ERR_FAIL_COND_V_MSG(!body.is_valid(), Ref<HegelResult>(), "A valid property Callable is required");
    HegelErrorLogger::ParentScope parent_scope;
    Ref<HegelRun> run = Hegel::start(name, options);
    while (true) {
        Ref<HegelTestCase> test_case = run->next();
        if (test_case.is_null()) {
            break;
        }
        Variant returned = body.call(test_case);
        test_case->restore_error_output();
        run->complete(test_case, returned);
    }
    return run->finish();
}

Ref<HegelRun> Hegel::start(const String &name, const Dictionary &options) {
    Ref<HegelRun> run = memnew(HegelRun);
    run->start(name, options);
    return run;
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

Ref<HegelGenerator> Hegel::unique_arrays(const Ref<HegelGenerator> &elements, int64_t min_size, int64_t max_size, const Callable &key) {
    ERR_FAIL_COND_V(!valid_sizes(min_size, max_size), Ref<HegelGenerator>());
    Ref<HegelGenerator> generator = single_child(HegelGenerator::UNIQUE_ARRAY, "hegel.lists", elements);
    if (generator.is_valid()) {
        generator->set_size_bounds(min_size, max_size);
        generator->set_function(key);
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

Ref<HegelGenerator> Hegel::flat_map(const Ref<HegelGenerator> &source, const Callable &function) {
    ERR_FAIL_COND_V_MSG(!function.is_valid(), Ref<HegelGenerator>(), "A valid flat_map Callable is required");
    Ref<HegelGenerator> generator = single_child(HegelGenerator::FLAT_MAP, "hegel.flat_map", source);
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

Ref<HegelGenerator> Hegel::vector2i(const Ref<HegelGenerator> &components) {
    return single_child(HegelGenerator::VECTOR2I, "hegel.vector2i", components);
}

Ref<HegelGenerator> Hegel::vector3i(const Ref<HegelGenerator> &components) {
    return single_child(HegelGenerator::VECTOR3I, "hegel.vector3i", components);
}

Ref<HegelGenerator> Hegel::rect2(const Ref<HegelGenerator> &position, const Ref<HegelGenerator> &size) {
    ERR_FAIL_COND_V_MSG(position.is_null() || size.is_null(), Ref<HegelGenerator>(), "Position and size generators are required");
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::RECT2, "hegel.rect2");
    Array children;
    children.append(position);
    children.append(size);
    generator->set_children(children);
    return generator;
}

Ref<HegelGenerator> Hegel::color(const Ref<HegelGenerator> &components) {
    return single_child(HegelGenerator::COLOR, "hegel.color", components);
}

Ref<HegelGenerator> Hegel::string_name(int64_t min_size, int64_t max_size, const String &alphabet) {
    ERR_FAIL_COND_V(!valid_sizes(min_size, max_size), Ref<HegelGenerator>());
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::STRING_NAME, "hegel.string_name");
    generator->set_size_bounds(min_size, max_size);
    generator->set_text(alphabet);
    return generator;
}

namespace {

Ref<HegelGenerator> packed_arrays(HegelGenerator::Kind kind, const String &label, const Ref<HegelGenerator> &elements, int64_t min_size, int64_t max_size) {
    ERR_FAIL_COND_V(!valid_sizes(min_size, max_size), Ref<HegelGenerator>());
    Ref<HegelGenerator> generator = single_child(kind, label, elements);
    if (generator.is_valid()) {
        generator->set_size_bounds(min_size, max_size);
    }
    return generator;
}

}

Ref<HegelGenerator> Hegel::packed_int32_arrays(const Ref<HegelGenerator> &elements, int64_t min_size, int64_t max_size) {
    return packed_arrays(HegelGenerator::PACKED_INT32, "hegel.packed_int32_arrays", elements, min_size, max_size);
}

Ref<HegelGenerator> Hegel::packed_int64_arrays(const Ref<HegelGenerator> &elements, int64_t min_size, int64_t max_size) {
    return packed_arrays(HegelGenerator::PACKED_INT64, "hegel.packed_int64_arrays", elements, min_size, max_size);
}

Ref<HegelGenerator> Hegel::packed_float32_arrays(const Ref<HegelGenerator> &elements, int64_t min_size, int64_t max_size) {
    return packed_arrays(HegelGenerator::PACKED_FLOAT32, "hegel.packed_float32_arrays", elements, min_size, max_size);
}

Ref<HegelGenerator> Hegel::packed_float64_arrays(const Ref<HegelGenerator> &elements, int64_t min_size, int64_t max_size) {
    return packed_arrays(HegelGenerator::PACKED_FLOAT64, "hegel.packed_float64_arrays", elements, min_size, max_size);
}

Ref<HegelGenerator> Hegel::packed_string_arrays(const Ref<HegelGenerator> &elements, int64_t min_size, int64_t max_size) {
    return packed_arrays(HegelGenerator::PACKED_STRING, "hegel.packed_string_arrays", elements, min_size, max_size);
}

Ref<HegelGenerator> Hegel::packed_vector2_arrays(const Ref<HegelGenerator> &elements, int64_t min_size, int64_t max_size) {
    return packed_arrays(HegelGenerator::PACKED_VECTOR2, "hegel.packed_vector2_arrays", elements, min_size, max_size);
}

Ref<HegelGenerator> Hegel::packed_vector3_arrays(const Ref<HegelGenerator> &elements, int64_t min_size, int64_t max_size) {
    return packed_arrays(HegelGenerator::PACKED_VECTOR3, "hegel.packed_vector3_arrays", elements, min_size, max_size);
}

Ref<HegelGenerator> Hegel::packed_color_arrays(const Ref<HegelGenerator> &elements, int64_t min_size, int64_t max_size) {
    return packed_arrays(HegelGenerator::PACKED_COLOR, "hegel.packed_color_arrays", elements, min_size, max_size);
}

Ref<HegelGenerator> Hegel::from_regex(const String &pattern, bool fullmatch) {
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::REGEX, "hegel.from_regex");
    generator->set_text(pattern);
    generator->set_flag(fullmatch);
    return generator;
}

Ref<HegelGenerator> Hegel::emails() {
    return HegelGenerator::create(HegelGenerator::EMAIL, "hegel.emails");
}

Ref<HegelGenerator> Hegel::urls() {
    return HegelGenerator::create(HegelGenerator::URL, "hegel.urls");
}

Ref<HegelGenerator> Hegel::domains(int64_t max_length) {
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::DOMAIN_NAME, "hegel.domains");
    generator->set_integer_bounds(max_length, max_length);
    return generator;
}

Ref<HegelGenerator> Hegel::ip_addresses(int64_t version) {
    ERR_FAIL_COND_V_MSG(version != 0 && version != 4 && version != 6, Ref<HegelGenerator>(), "IP version must be 0, 4, or 6");
    const char *label = "hegel.ip_addresses";
    if (version == 4) {
        label = "hegel.ip_addresses.v4";
    } else if (version == 6) {
        label = "hegel.ip_addresses.v6";
    }
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::IP_ADDRESS, label);
    generator->set_integer_bounds(version, version);
    return generator;
}

Ref<HegelGenerator> Hegel::uuids(int64_t version) {
    ERR_FAIL_COND_V_MSG(version < 0 || version > 8, Ref<HegelGenerator>(), "UUID version must be 0 or between 1 and 8");
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::UUID, "hegel.uuids");
    generator->set_integer_bounds(version, version);
    return generator;
}

Ref<HegelGenerator> Hegel::dates(const Dictionary &minimum, const Dictionary &maximum) {
    Dictionary max = maximum;
    if (max.is_empty()) {
        max["year"] = 9999;
        max["month"] = 12;
        max["day"] = 31;
    }
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::DATE, "hegel.dates");
    generator->set_bounds(minimum, max);
    return generator;
}

Ref<HegelGenerator> Hegel::times(const Dictionary &minimum, const Dictionary &maximum, int64_t precision) {
    Dictionary max = maximum;
    if (max.is_empty()) {
        max["hour"] = 23;
        max["minute"] = 59;
        max["second"] = 59;
        max["nanosecond"] = 999999999;
    }
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::TIME, "hegel.times");
    generator->set_bounds(minimum, max);
    generator->set_precision(precision);
    return generator;
}

Ref<HegelGenerator> Hegel::datetimes(const Dictionary &minimum, const Dictionary &maximum, int64_t precision) {
    Dictionary max = maximum;
    if (max.is_empty()) {
        max["year"] = 9999;
        max["month"] = 12;
        max["day"] = 31;
        max["hour"] = 23;
        max["minute"] = 59;
        max["second"] = 59;
        max["nanosecond"] = 999999999;
    }
    Ref<HegelGenerator> generator = HegelGenerator::create(HegelGenerator::DATETIME, "hegel.datetimes");
    generator->set_bounds(minimum, max);
    generator->set_precision(precision);
    return generator;
}

Ref<HegelGenerator> Hegel::recursive(const Ref<HegelGenerator> &leaf, const Callable &branch, int64_t max_depth, int64_t max_leaves) {
    ERR_FAIL_COND_V_MSG(leaf.is_null() || !branch.is_valid(), Ref<HegelGenerator>(), "A leaf generator and branch Callable are required");
    ERR_FAIL_COND_V_MSG(max_depth < 0 || max_leaves < 0, Ref<HegelGenerator>(), "Recursive limits must be non-negative");
    Ref<HegelGenerator> generator = single_child(HegelGenerator::RECURSIVE, "hegel.recursive", leaf);
    generator->set_function(branch);
    generator->set_integer_bounds(max_depth, max_leaves);
    return generator;
}
