#include "hegel_generator.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/char_string.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cfloat>
#include <cstring>
#include <limits>

#include "hegel_test_case.h"

using namespace godot;

void HegelGenerator::_bind_methods() {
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
}

void HegelGenerator::set_function(const Callable &p_function) {
    function = p_function;
}

HegelGenerator::Kind HegelGenerator::get_kind() const {
    return kind;
}

bool HegelGenerator::draw(HegelTestCase &tc, Variant &out) {
    if (!tc.handle_result(hegel_start_span(tc.context, tc.test_case, label))) {
        return false;
    }
    if (!draw_raw(tc, out)) {
        return false;
    }
    return tc.handle_result(hegel_stop_span(tc.context, tc.test_case, false));
}

bool HegelGenerator::draw_components(HegelTestCase &tc, Variant &out, int count) {
    Ref<HegelGenerator> component = children[0];
    double components[4] = {};
    for (int i = 0; i < count; i++) {
        Variant value;
        if (!component->draw(tc, value)) {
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

bool HegelGenerator::draw_collection(HegelTestCase &tc, Variant &out, bool dictionary) {
    hegel_collection_t *collection = nullptr;
    hegel_result_t result = hegel_new_collection(tc.context, tc.test_case, min_integer, max_integer, &collection);
    if (!tc.handle_result(result)) {
        return false;
    }

    Array array;
    Dictionary map;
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
        if (!first_generator->draw(tc, first)) {
            break;
        }
        if (!dictionary) {
            array.append(first);
            continue;
        }

        Variant second;
        Ref<HegelGenerator> second_generator = children[1];
        if (!second_generator->draw(tc, second)) {
            break;
        }
        if (map.has(first)) {
            hegel_result_t rejected = hegel_collection_reject(tc.context, tc.test_case, collection, nullptr);
            if (!tc.handle_result(rejected)) {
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
        case TEXT: {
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
            hegel_string_generator_t *string_generator = nullptr;
            result = hegel_string_generator_text(tc.context, min_integer, max_integer, &codec,
                    0, UINT32_MAX, categories, 0, excluded_categories, excluded_count,
                    include, exclude, &string_generator);
            if (!tc.handle_result(result)) {
                return false;
            }
            hegel_owned_string_t generated = {nullptr, 0};
            result = hegel_generate_string(tc.context, tc.test_case, string_generator, &generated);
            if (!tc.handle_result(result)) {
                hegel_string_generator_free(tc.context, string_generator);
                return false;
            }
            out = String::utf8(generated.data, generated.len);
            tc.handle_result(hegel_owned_string_free(tc.context, &generated));
            tc.handle_result(hegel_string_generator_free(tc.context, string_generator));
            return tc.is_active();
        }
        case BINARY: {
            hegel_generate_bytes_result_t generated = {nullptr, 0};
            result = hegel_generate_bytes(tc.context, tc.test_case, min_integer, max_integer, &generated);
            if (!tc.handle_result(result)) {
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
            return draw_collection(tc, out, false);
        case DICTIONARY:
            return draw_collection(tc, out, true);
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
            if (!source->draw(tc, value)) {
                return false;
            }
            out = function.call(value);
            return true;
        }
        case FILTER: {
            Ref<HegelGenerator> source = children[0];
            uint64_t attempt_label = label_from_name("hegel.filter.attempt");
            for (int attempt = 0; attempt < HEGEL_FILTER_ATTEMPTS; attempt++) {
                if (!tc.handle_result(hegel_start_span(tc.context, tc.test_case, attempt_label))) {
                    return false;
                }
                Variant value;
                if (!source->draw(tc, value)) {
                    return false;
                }
                bool accepted = function.call(value);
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
        case COLOR:
            return draw_components(tc, out, 4);
    }
    return false;
}
