#include "hegel_generator.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_float64_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_int64_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector2i.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector3i.hpp>

#include <cfloat>
#include <cstring>
#include <vector>

#include "hegel_test_case.h"

using namespace godot;

namespace {

String hexadecimal(uint64_t value, int width) {
    String digits = String::num_int64(static_cast<int64_t>(value), 16);
    while (digits.length() < width) {
        digits = String("0") + digits;
    }
    return digits;
}

hegel_context_t *utility_context = nullptr;

hegel_context_t *labels_context() {
    if (!utility_context) {
        utility_context = hegel_context_new();
    }
    return utility_context;
}

hegel_string_t borrowed(const CharString &string) {
    return {string.get_data(), static_cast<size_t>(string.length())};
}

hegel_date_t date_value(const Dictionary &value) {
    return {static_cast<int32_t>(int64_t(value.get("year", 1))),
        static_cast<uint8_t>(int64_t(value.get("month", 1))),
        static_cast<uint8_t>(int64_t(value.get("day", 1)))};
}

hegel_time_t time_value(const Dictionary &value) {
    return {static_cast<uint8_t>(int64_t(value.get("hour", 0))),
        static_cast<uint8_t>(int64_t(value.get("minute", 0))),
        static_cast<uint8_t>(int64_t(value.get("second", 0))),
        static_cast<uint32_t>(int64_t(value.get("nanosecond", 0)))};
}

Dictionary date_dictionary(const hegel_date_t &value) {
    Dictionary result;
    result["year"] = value.year;
    result["month"] = value.month;
    result["day"] = value.day;
    return result;
}

Dictionary time_dictionary(const hegel_time_t &value) {
    Dictionary result;
    result["hour"] = value.hour;
    result["minute"] = value.minute;
    result["second"] = value.second;
    result["nanosecond"] = value.nanosecond;
    return result;
}

}

void HegelGenerator::_bind_methods() {
}

HegelGenerator::~HegelGenerator() {
    if (!string_generator) {
        return;
    }
    hegel_context_t *context = hegel_context_new();
    hegel_string_generator_free(context, string_generator);
    hegel_context_free(context);
}

void HegelGenerator::shutdown() {
    if (!utility_context) {
        return;
    }
    hegel_context_free(utility_context);
    utility_context = nullptr;
}

Ref<HegelGenerator> HegelGenerator::create(Kind p_kind, const String &p_label) {
    Ref<HegelGenerator> generator = memnew(HegelGenerator);
    generator->kind = p_kind;
    generator->label = label_from_name(p_label);
    return generator;
}

uint64_t HegelGenerator::label_from_name(const String &p_name) {
    CharString bytes = p_name.utf8();
    uint64_t hash = 14695981039346656037ULL;
    for (int i = 0; i < bytes.length(); i++) {
        hash ^= static_cast<uint8_t>(bytes[i]);
        hash *= 1099511628211ULL;
    }
    return hash;
}

void HegelGenerator::set_integer_bounds(int64_t p_min, int64_t p_max) {
    min_integer = p_min;
    max_integer = p_max;
}

void HegelGenerator::set_float_bounds(double p_min, double p_max, bool p_nan, bool p_infinity, bool p_exclude_min, bool p_exclude_max) {
    min_float = p_min;
    max_float = p_max;
    allow_nan = p_nan;
    allow_infinity = p_infinity;
    exclude_min = p_exclude_min;
    exclude_max = p_exclude_max;
}

void HegelGenerator::set_probability(double p_probability) {
    probability = p_probability;
}

void HegelGenerator::set_size_bounds(int64_t p_min, int64_t p_max) {
    min_integer = p_min;
    max_integer = p_max;
}

void HegelGenerator::set_text(const String &p_text) {
    text = p_text;
}

void HegelGenerator::set_constant(const Variant &p_value) {
    constant = p_value;
}

void HegelGenerator::set_values(const Array &p_values) {
    values = p_values.duplicate(true);
}

void HegelGenerator::set_children(const Array &p_children) {
    children = p_children;
    if (children.is_empty()) {
        return;
    }
    std::vector<uint64_t> parts;
    parts.reserve(static_cast<size_t>(children.size()) + 1);
    parts.push_back(label);
    for (int i = 0; i < children.size(); i++) {
        Ref<HegelGenerator> child = children[i];
        if (child.is_null()) {
            return;
        }
        parts.push_back(child->label);
    }
    uint64_t combined = 0;
    if (hegel_label_combine(labels_context(), parts.data(), parts.size(), &combined) == HEGEL_OK) {
        label = combined;
    }
}

void HegelGenerator::set_function(const Callable &p_function) {
    function = p_function;
}

void HegelGenerator::set_flag(bool p_flag) {
    flag = p_flag;
}

void HegelGenerator::set_precision(int p_precision) {
    precision = p_precision;
}

void HegelGenerator::set_bounds(const Dictionary &p_minimum, const Dictionary &p_maximum) {
    first_bounds = p_minimum;
    second_bounds = p_maximum;
}

bool HegelGenerator::draw(HegelTestCase &tc, Variant &out) {
    if (!tc.handle_result(hegel_start_span(tc.context, tc.test_case, label))) {
        return false;
    }
    bool ok = draw_raw(tc, out);
    // HEGEL_E_RETRY closes the spans the attempt left open.
    if (tc.state == HegelTestCase::RETRY) {
        return false;
    }
    bool closed = tc.handle_result(hegel_stop_span(tc.context, tc.test_case, false));
    return ok && closed;
}

bool HegelGenerator::draw_components(HegelTestCase &tc, Variant &out, int count) {
    Ref<HegelGenerator> component = children[0];
    double components[4] = {};
    for (int i = 0; i < count; i++) {
        Variant value;
        if (!component->draw(tc, value) || !tc.is_active()) {
            return false;
        }
        components[i] = value;
    }
    if (count == 2) {
        out = Vector2(components[0], components[1]);
    } else if (count == 3) {
        out = Vector3(components[0], components[1], components[2]);
    } else {
        out = Color(components[0], components[1], components[2], components[3]);
    }
    return true;
}

bool HegelGenerator::draw_integer_components(HegelTestCase &tc, Variant &out, int count) {
    Ref<HegelGenerator> component = children[0];
    int64_t components[3] = {};
    for (int i = 0; i < count; i++) {
        Variant value;
        if (!component->draw(tc, value) || !tc.is_active()) {
            return false;
        }
        components[i] = value;
    }
    if (count == 2) {
        out = Vector2i(components[0], components[1]);
    } else {
        out = Vector3i(components[0], components[1], components[2]);
    }
    return true;
}

bool HegelGenerator::draw_packed(HegelTestCase &tc, Variant &out) {
    Variant generated;
    if (!draw_collection(tc, generated) || !tc.is_active()) {
        return false;
    }
    Array values = generated;
    switch (kind) {
        case PACKED_INT32: {
            PackedInt32Array packed;
            packed.resize(values.size());
            for (int i = 0; i < values.size(); i++) {
                packed[i] = values[i];
            }
            out = packed;
            break;
        }
        case PACKED_INT64: {
            PackedInt64Array packed;
            packed.resize(values.size());
            for (int i = 0; i < values.size(); i++) {
                packed[i] = values[i];
            }
            out = packed;
            break;
        }
        case PACKED_FLOAT32: {
            PackedFloat32Array packed;
            packed.resize(values.size());
            for (int i = 0; i < values.size(); i++) {
                packed[i] = values[i];
            }
            out = packed;
            break;
        }
        case PACKED_FLOAT64: {
            PackedFloat64Array packed;
            packed.resize(values.size());
            for (int i = 0; i < values.size(); i++) {
                packed[i] = values[i];
            }
            out = packed;
            break;
        }
        case PACKED_STRING: {
            PackedStringArray packed;
            packed.resize(values.size());
            for (int i = 0; i < values.size(); i++) {
                packed[i] = values[i];
            }
            out = packed;
            break;
        }
        case PACKED_VECTOR2: {
            PackedVector2Array packed;
            packed.resize(values.size());
            for (int i = 0; i < values.size(); i++) {
                packed[i] = values[i];
            }
            out = packed;
            break;
        }
        case PACKED_VECTOR3: {
            PackedVector3Array packed;
            packed.resize(values.size());
            for (int i = 0; i < values.size(); i++) {
                packed[i] = values[i];
            }
            out = packed;
            break;
        }
        case PACKED_COLOR: {
            PackedColorArray packed;
            packed.resize(values.size());
            for (int i = 0; i < values.size(); i++) {
                packed[i] = values[i];
            }
            out = packed;
            break;
        }
        default:
            return false;
    }
    return true;
}

bool HegelGenerator::cache_string(HegelTestCase &tc, hegel_string_generator_t *generator, hegel_result_t result, Variant &out) {
    if (!tc.handle_result(result)) {
        hegel_string_generator_free(tc.context, generator);
        return false;
    }
    string_generator = generator;
    return draw_string(tc, string_generator, out);
}

bool HegelGenerator::draw_string(HegelTestCase &tc, hegel_string_generator_t *generator, Variant &out) {
    hegel_owned_string_t generated = {nullptr, 0};
    hegel_result_t result = hegel_generate_string(tc.context, tc.test_case, generator, &generated);
    if (!tc.handle_result(result)) {
        hegel_owned_string_free(tc.context, &generated);
        return false;
    }
    out = String::utf8(generated.data, generated.len);
    tc.handle_result(hegel_owned_string_free(tc.context, &generated));
    return tc.is_active();
}

bool HegelGenerator::draw_collection(HegelTestCase &tc, Variant &out) {
    bool dictionary = kind == DICTIONARY;
    bool unique = kind == UNIQUE_ARRAY;
    hegel_collection_t *collection = nullptr;
    hegel_result_t result = hegel_new_collection(tc.context, tc.test_case, min_integer, max_integer, &collection);
    if (!tc.handle_result(result)) {
        return false;
    }

    Array array;
    Dictionary map;
    Dictionary seen;
    while (tc.is_active()) {
        bool more = false;
        result = hegel_collection_more(tc.context, tc.test_case, collection, &more);
        if (!tc.handle_result(result)) {
            break;
        }
        if (!more) {
            break;
        }

        Variant first;
        Ref<HegelGenerator> first_generator = children[0];
        if (!first_generator->draw(tc, first) || !tc.is_active()) {
            break;
        }
        if (unique) {
            Variant key = function.is_valid() ? function.call(first) : first;
            if (!tc.is_active()) {
                break;
            }
            if (seen.has(key)) {
                if (!tc.handle_result(hegel_collection_reject(tc.context, tc.test_case, collection, nullptr))) {
                    break;
                }
                continue;
            }
            seen[key] = true;
            array.append(first);
            continue;
        }
        if (!dictionary) {
            array.append(first);
            continue;
        }

        Variant second;
        Ref<HegelGenerator> second_generator = children[1];
        if (!second_generator->draw(tc, second) || !tc.is_active()) {
            break;
        }
        if (map.has(first)) {
            if (!tc.handle_result(hegel_collection_reject(tc.context, tc.test_case, collection, nullptr))) {
                break;
            }
        } else {
            map[first] = second;
        }
    }
    tc.handle_result(hegel_collection_free(tc.context, collection));
    if (!tc.is_active()) {
        return false;
    }
    out = dictionary ? Variant(map) : Variant(array);
    return true;
}

bool HegelGenerator::draw_recursive(HegelTestCase &tc, Variant &out) {
    hegel_recursion_t *scope = nullptr;
    hegel_result_t result = hegel_new_recursion(tc.context, tc.test_case, min_integer, max_integer, &scope);
    if (!tc.handle_result(result)) {
        return false;
    }

    while (true) {
        Ref<HegelGenerator> root = HegelGenerator::create(RECURSIVE_CHILD, "hegel.recursive");
        root->recursion = scope;
        root->recursion_depth = 0;
        root->children = children;
        root->function = function;
        root->label = label;
        if (root->draw_recursive_subtree(tc, out)) {
            tc.handle_result(hegel_recursion_free(tc.context, scope));
            return tc.is_active();
        }
        if (tc.state != HegelTestCase::RETRY) {
            tc.handle_result(hegel_recursion_free(tc.context, scope));
            return false;
        }
        int retry = tc.recursion_retry;
        tc.recursion_retry = 0;
        if (retry == 1) {
            result = hegel_recursion_retry(tc.context, tc.test_case, scope);
            if (!tc.handle_result(result)) {
                hegel_recursion_free(tc.context, scope);
                return false;
            }
        }
        tc.state = HegelTestCase::ACTIVE;
    }
}

bool HegelGenerator::draw_recursive_subtree(HegelTestCase &tc, Variant &out) {
    bool branch = false;
    hegel_result_t result = hegel_recursion_branch(tc.context, tc.test_case, recursion, recursion_depth, &branch);
    if (!tc.handle_result(result)) {
        return false;
    }

    if (branch) {
        Ref<HegelGenerator> child = HegelGenerator::create(RECURSIVE_CHILD, "hegel.recursive");
        child->recursion = recursion;
        child->recursion_depth = recursion_depth + 1;
        child->children = children;
        child->function = function;
        child->label = label;
        Ref<HegelGenerator> combined = function.call(child);
        if (!tc.is_active()) {
            return false;
        }
        if (combined.is_null()) {
            tc.capture_failure("The recursive branch must return a generator", "hegel.recursive");
            return false;
        }
        if (!combined->draw(tc, out)) {
            return false;
        }
    } else {
        result = hegel_recursion_leaf(tc.context, tc.test_case, recursion);
        if (result == HEGEL_E_RETRY) {
            tc.state = HegelTestCase::RETRY;
            tc.recursion_retry = 1;
            return false;
        }
        if (!tc.handle_result(result)) {
            return false;
        }
        Ref<HegelGenerator> leaf = children[0];
        if (!leaf->draw(tc, out)) {
            return false;
        }
    }

    if (recursion_depth == 0) {
        result = hegel_recursion_finish(tc.context, tc.test_case, recursion);
        if (result == HEGEL_E_RETRY) {
            tc.state = HegelTestCase::RETRY;
            tc.recursion_retry = 2;
            return false;
        }
        if (!tc.handle_result(result)) {
            return false;
        }
    }
    return tc.is_active();
}

bool HegelGenerator::draw_raw(HegelTestCase &tc, Variant &out) {
    hegel_result_t result = HEGEL_OK;
    switch (kind) {
        case INTEGER: {
            int64_t value = 0;
            result = hegel_generate_integer(tc.context, tc.test_case, min_integer, max_integer, &value);
            out = value;
            return tc.handle_result(result);
        }
        case FLOAT: {
            double value = 0.0;
            result = hegel_generate_float(tc.context, tc.test_case, 64, min_float, max_float,
                    allow_nan, allow_infinity, exclude_min, exclude_max, DBL_TRUE_MIN, &value);
            out = value;
            return tc.handle_result(result);
        }
        case BOOLEAN: {
            bool value = false;
            result = hegel_generate_boolean(tc.context, tc.test_case, probability, false, false, &value);
            out = value;
            return tc.handle_result(result);
        }
        case TEXT:
        case STRING_NAME: {
            if (string_generator) {
                if (!draw_string(tc, string_generator, out)) {
                    return false;
                }
                if (kind == STRING_NAME) {
                    out = StringName(String(out));
                }
                return true;
            }
            CharString codec_bytes = String("utf-8").utf8();
            CharString alphabet_bytes = text.utf8();
            CharString excluded_category = String("Cs").utf8();
            hegel_string_t codec = {codec_bytes.get_data(), static_cast<size_t>(codec_bytes.length())};
            hegel_string_t include = {alphabet_bytes.get_data(), static_cast<size_t>(alphabet_bytes.length())};
            hegel_string_t exclude = {nullptr, 0};
            hegel_string_t excluded = {excluded_category.get_data(), static_cast<size_t>(excluded_category.length())};
            const hegel_string_t *categories = text.is_empty() ? nullptr : &include;
            const hegel_string_t *excluded_categories = text.is_empty() ? &excluded : nullptr;
            size_t excluded_count = text.is_empty() ? 1 : 0;
            hegel_string_generator_t *generator = nullptr;
            result = hegel_string_generator_text(tc.context, min_integer, max_integer, &codec,
                    0, UINT32_MAX, categories, 0, excluded_categories, excluded_count,
                    include, exclude, &generator);
            if (!cache_string(tc, generator, result, out)) {
                return false;
            }
            if (kind == STRING_NAME) {
                out = StringName(String(out));
            }
            return true;
        }
        case REGEX: {
            if (string_generator) {
                return draw_string(tc, string_generator, out);
            }
            CharString pattern = text.utf8();
            hegel_string_generator_t *generator = nullptr;
            result = hegel_string_generator_regex(tc.context, borrowed(pattern), flag, nullptr, &generator);
            return cache_string(tc, generator, result, out);
        }
        case EMAIL:
        case URL:
        case DOMAIN_NAME: {
            if (string_generator) {
                return draw_string(tc, string_generator, out);
            }
            hegel_string_generator_t *generator = nullptr;
            if (kind == EMAIL) {
                result = hegel_string_generator_email(tc.context, &generator);
            } else if (kind == URL) {
                result = hegel_string_generator_url(tc.context, &generator);
            } else {
                result = hegel_string_generator_domain(tc.context, min_integer, &generator);
            }
            return cache_string(tc, generator, result, out);
        }
        case BINARY: {
            hegel_generate_bytes_result_t generated = {nullptr, 0};
            result = hegel_generate_bytes(tc.context, tc.test_case, min_integer, max_integer, &generated);
            if (!tc.handle_result(result)) {
                hegel_generate_bytes_result_free(tc.context, &generated);
                return false;
            }
            PackedByteArray bytes;
            bytes.resize(generated.len);
            if (generated.len > 0) {
                std::memcpy(bytes.ptrw(), generated.data, generated.len);
            }
            out = bytes;
            return tc.handle_result(hegel_generate_bytes_result_free(tc.context, &generated));
        }
        case SAMPLED: {
            int64_t index = 0;
            result = hegel_generate_integer(tc.context, tc.test_case, 0, values.size() - 1, &index);
            if (!tc.handle_result(result)) {
                return false;
            }
            out = values[index];
            return true;
        }
        case CONSTANT:
            out = constant;
            return true;
        case ARRAY:
        case UNIQUE_ARRAY:
        case DICTIONARY:
            return draw_collection(tc, out);
        case PACKED_INT32:
        case PACKED_INT64:
        case PACKED_FLOAT32:
        case PACKED_FLOAT64:
        case PACKED_STRING:
        case PACKED_VECTOR2:
        case PACKED_VECTOR3:
        case PACKED_COLOR:
            return draw_packed(tc, out);
        case OPTIONAL: {
            bool present = false;
            result = hegel_generate_boolean(tc.context, tc.test_case, probability, false, false, &present);
            if (!tc.handle_result(result)) {
                return false;
            }
            if (!present) {
                out = Variant();
                return true;
            }
            Ref<HegelGenerator> source = children[0];
            return source->draw(tc, out);
        }
        case ONE_OF: {
            int64_t index = 0;
            result = hegel_generate_integer(tc.context, tc.test_case, 0, children.size() - 1, &index);
            if (!tc.handle_result(result)) {
                return false;
            }
            Ref<HegelGenerator> source = children[index];
            return source->draw(tc, out);
        }
        case MAP: {
            Variant value;
            Ref<HegelGenerator> source = children[0];
            if (!source->draw(tc, value) || !tc.is_active()) {
                return false;
            }
            out = function.call(value);
            return tc.is_active();
        }
        case FLAT_MAP: {
            Variant value;
            Ref<HegelGenerator> source = children[0];
            if (!source->draw(tc, value) || !tc.is_active()) {
                return false;
            }
            Ref<HegelGenerator> next = function.call(value);
            if (!tc.is_active()) {
                return false;
            }
            if (next.is_null()) {
                tc.capture_failure("flat_map must return a generator", "hegel.flat_map");
                return false;
            }
            return next->draw(tc, out);
        }
        case FILTER: {
            static const uint64_t attempt_label = label_from_name("hegel.filter.attempt");
            Ref<HegelGenerator> source = children[0];
            for (int attempt = 0; attempt < HEGEL_FILTER_ATTEMPTS; attempt++) {
                if (!tc.handle_result(hegel_start_span(tc.context, tc.test_case, attempt_label))) {
                    return false;
                }
                Variant value;
                bool drew = source->draw(tc, value);
                if (tc.state == HegelTestCase::RETRY) {
                    return false;
                }
                if (!drew || !tc.is_active()) {
                    tc.handle_result(hegel_stop_span(tc.context, tc.test_case, false));
                    return false;
                }
                bool accepted = function.call(value);
                if (tc.state == HegelTestCase::RETRY) {
                    return false;
                }
                if (!tc.is_active()) {
                    tc.handle_result(hegel_stop_span(tc.context, tc.test_case, false));
                    return false;
                }
                if (!tc.handle_result(hegel_stop_span(tc.context, tc.test_case, !accepted))) {
                    return false;
                }
                if (accepted) {
                    out = value;
                    return true;
                }
            }
            tc.reject();
            return false;
        }
        case COMPOSITE:
            out = function.call(Variant(&tc));
            return tc.is_active();
        case VECTOR2:
            return draw_components(tc, out, 2);
        case VECTOR3:
            return draw_components(tc, out, 3);
        case VECTOR2I:
            return draw_integer_components(tc, out, 2);
        case VECTOR3I:
            return draw_integer_components(tc, out, 3);
        case RECT2: {
            Variant position;
            Variant size;
            Ref<HegelGenerator> position_generator = children[0];
            Ref<HegelGenerator> size_generator = children[1];
            if (!position_generator->draw(tc, position) || !tc.is_active()) {
                return false;
            }
            if (!size_generator->draw(tc, size) || !tc.is_active()) {
                return false;
            }
            out = Rect2(position, size);
            return true;
        }
        case COLOR:
            return draw_components(tc, out, 4);
        case IP_ADDRESS: {
            int version = min_integer;
            if (version == 0) {
                bool ipv6 = false;
                if (!tc.handle_result(hegel_generate_boolean(tc.context, tc.test_case, 0.5, false, false, &ipv6))) {
                    return false;
                }
                version = ipv6 ? 6 : 4;
            }
            uint8_t bytes[16] = {};
            int count = version == 4 ? 4 : 16;
            result = version == 4 ? hegel_generate_ipv4(tc.context, tc.test_case, bytes)
                                  : hegel_generate_ipv6(tc.context, tc.test_case, bytes);
            if (!tc.handle_result(result)) {
                return false;
            }
            PackedStringArray parts;
            if (version == 4) {
                for (int i = 0; i < count; i++) {
                    parts.append(String::num_int64(bytes[i]));
                }
                out = String(".").join(parts);
            } else {
                for (int i = 0; i < count; i += 2) {
                    parts.append(hexadecimal((bytes[i] << 8) | bytes[i + 1], 4));
                }
                out = String(":").join(parts);
            }
            return true;
        }
        case UUID: {
            uint8_t bytes[16] = {};
            bool has_version = min_integer != 0;
            result = hegel_generate_uuid(tc.context, tc.test_case, min_integer, has_version, bytes);
            if (!tc.handle_result(result)) {
                return false;
            }
            String value;
            for (int i = 0; i < 16; i++) {
                value += hexadecimal(bytes[i], 2);
                if (i == 3 || i == 5 || i == 7 || i == 9) {
                    value += "-";
                }
            }
            out = value;
            return true;
        }
        case DATE: {
            hegel_date_t value = {};
            result = hegel_generate_date(tc.context, tc.test_case, date_value(first_bounds), date_value(second_bounds), nullptr, &value);
            if (!tc.handle_result(result)) {
                return false;
            }
            out = date_dictionary(value);
            return true;
        }
        case TIME: {
            hegel_time_t value = {};
            result = hegel_generate_time(tc.context, tc.test_case, time_value(first_bounds), time_value(second_bounds), precision, &value);
            if (!tc.handle_result(result)) {
                return false;
            }
            out = time_dictionary(value);
            return true;
        }
        case DATETIME: {
            hegel_datetime_t minimum = {date_value(first_bounds), time_value(first_bounds)};
            hegel_datetime_t maximum = {date_value(second_bounds), time_value(second_bounds)};
            hegel_datetime_t value = {};
            result = hegel_generate_datetime(tc.context, tc.test_case, minimum, maximum, precision, &value);
            if (!tc.handle_result(result)) {
                return false;
            }
            Dictionary dictionary = date_dictionary(value.date);
            dictionary.merge(time_dictionary(value.time));
            out = dictionary;
            return true;
        }
        case RECURSIVE:
            return draw_recursive(tc, out);
        case RECURSIVE_CHILD:
            return draw_recursive_subtree(tc, out);
    }
    return false;
}
