#ifndef HEGEL_GENERATOR_H
#define HEGEL_GENERATOR_H

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

#include <hegel.h>

#include <cstdint>

namespace godot {

class HegelTestCase;

class HegelGenerator : public RefCounted {
    GDCLASS(HegelGenerator, RefCounted)

public:
    enum Kind {
        INTEGER,
        FLOAT,
        BOOLEAN,
        TEXT,
        BINARY,
        SAMPLED,
        CONSTANT,
        ARRAY,
        UNIQUE_ARRAY,
        DICTIONARY,
        OPTIONAL,
        ONE_OF,
        MAP,
        FLAT_MAP,
        FILTER,
        COMPOSITE,
        VECTOR2,
        VECTOR3,
        VECTOR2I,
        VECTOR3I,
        RECT2,
        COLOR,
        STRING_NAME,
        PACKED_INT32,
        PACKED_INT64,
        PACKED_FLOAT32,
        PACKED_FLOAT64,
        PACKED_STRING,
        PACKED_VECTOR2,
        PACKED_VECTOR3,
        PACKED_COLOR,
        REGEX,
        EMAIL,
        URL,
        DOMAIN_NAME,
        IP_ADDRESS,
        UUID,
        DATE,
        TIME,
        DATETIME,
        RECURSIVE,
        RECURSIVE_CHILD,
    };

private:
    Kind kind = CONSTANT;
    int64_t min_integer = 0;
    int64_t max_integer = 0;
    double min_float = 0.0;
    double max_float = 0.0;
    double probability = 0.5;
    bool allow_nan = false;
    bool allow_infinity = false;
    bool exclude_min = false;
    bool exclude_max = false;
    bool flag = false;
    int precision = 0;
    int recursion_depth = 0;
    hegel_recursion_t *recursion = nullptr;
    hegel_string_generator_t *string_generator = nullptr;
    String text;
    Variant constant;
    Dictionary first_bounds;
    Dictionary second_bounds;
    Array values;
    Array children;
    Callable function;
    uint64_t label = 0;

    bool draw_raw(HegelTestCase &tc, Variant &out);
    bool draw_string(HegelTestCase &tc, hegel_string_generator_t *generator, Variant &out);
    bool cache_string(HegelTestCase &tc, hegel_string_generator_t *generator, hegel_result_t result, Variant &out);
    bool draw_collection(HegelTestCase &tc, Variant &out);
    bool draw_recursive(HegelTestCase &tc, Variant &out);
    bool draw_recursive_subtree(HegelTestCase &tc, Variant &out);
    bool draw_components(HegelTestCase &tc, Variant &out, int count);
    bool draw_integer_components(HegelTestCase &tc, Variant &out, int count);
    bool draw_packed(HegelTestCase &tc, Variant &out);

protected:
    static void _bind_methods();

public:
    ~HegelGenerator();

    static void shutdown();
    static Ref<HegelGenerator> create(Kind p_kind, const String &p_label);
    static uint64_t label_from_name(const String &p_name);

    bool draw(HegelTestCase &tc, Variant &out);

    void set_integer_bounds(int64_t p_min, int64_t p_max);
    void set_float_bounds(double p_min, double p_max, bool p_nan, bool p_infinity, bool p_exclude_min, bool p_exclude_max);
    void set_probability(double p_probability);
    void set_size_bounds(int64_t p_min, int64_t p_max);
    void set_text(const String &p_text);
    void set_constant(const Variant &p_value);
    void set_values(const Array &p_values);
    void set_children(const Array &p_children);
    void set_function(const Callable &p_function);
    void set_flag(bool p_flag);
    void set_precision(int p_precision);
    void set_bounds(const Dictionary &p_minimum, const Dictionary &p_maximum);
};

}

#endif
