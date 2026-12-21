#ifndef HEGEL_API_H
#define HEGEL_API_H

#include <godot_cpp/classes/object.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

#include <cstdint>

#include "hegel_generator.h"
#include "hegel_result.h"

namespace godot {

class HegelRun;

class Hegel : public Object {
    GDCLASS(Hegel, Object)

protected:
    static void _bind_methods();

public:
    static Ref<HegelResult> run(const String &name, const Callable &body, const Dictionary &options = Dictionary());
    static Ref<HegelRun> start(const String &name, const Dictionary &options = Dictionary());
    static String version();
    static String engine_version();

    static Ref<HegelGenerator> integers(int64_t minimum = INT32_MIN, int64_t maximum = INT32_MAX);
    static Ref<HegelGenerator> floats(double minimum = -INFINITY, double maximum = INFINITY, bool allow_nan = false, bool allow_infinity = false, bool exclude_min = false, bool exclude_max = false);
    static Ref<HegelGenerator> booleans(double probability = 0.5);
    static Ref<HegelGenerator> text(int64_t min_size = 0, int64_t max_size = 100, const String &alphabet = "");
    static Ref<HegelGenerator> binary(int64_t min_size = 0, int64_t max_size = 100);
    static Ref<HegelGenerator> sampled_from(const Array &values);
    static Ref<HegelGenerator> just(const Variant &value);
    static Ref<HegelGenerator> arrays(const Ref<HegelGenerator> &elements, int64_t min_size = 0, int64_t max_size = 100);
    static Ref<HegelGenerator> unique_arrays(const Ref<HegelGenerator> &elements, int64_t min_size = 0, int64_t max_size = 100, const Callable &key = Callable());
    static Ref<HegelGenerator> dictionaries(const Ref<HegelGenerator> &keys, const Ref<HegelGenerator> &values, int64_t min_size = 0, int64_t max_size = 100);
    static Ref<HegelGenerator> optional(const Ref<HegelGenerator> &source, double probability = 0.5);
    static Ref<HegelGenerator> one_of(const Array &generators);
    static Ref<HegelGenerator> map(const Ref<HegelGenerator> &source, const Callable &function);
    static Ref<HegelGenerator> flat_map(const Ref<HegelGenerator> &source, const Callable &function);
    static Ref<HegelGenerator> filter(const Ref<HegelGenerator> &source, const Callable &predicate);
    static Ref<HegelGenerator> composite(const Callable &function);
    static Ref<HegelGenerator> vector2(const Ref<HegelGenerator> &components);
    static Ref<HegelGenerator> vector3(const Ref<HegelGenerator> &components);
    static Ref<HegelGenerator> vector2i(const Ref<HegelGenerator> &components);
    static Ref<HegelGenerator> vector3i(const Ref<HegelGenerator> &components);
    static Ref<HegelGenerator> rect2(const Ref<HegelGenerator> &position, const Ref<HegelGenerator> &size);
    static Ref<HegelGenerator> color(const Ref<HegelGenerator> &components);
    static Ref<HegelGenerator> string_name(int64_t min_size = 0, int64_t max_size = 100, const String &alphabet = "");
    static Ref<HegelGenerator> packed_int32_arrays(const Ref<HegelGenerator> &elements, int64_t min_size = 0, int64_t max_size = 100);
    static Ref<HegelGenerator> packed_int64_arrays(const Ref<HegelGenerator> &elements, int64_t min_size = 0, int64_t max_size = 100);
    static Ref<HegelGenerator> packed_float32_arrays(const Ref<HegelGenerator> &elements, int64_t min_size = 0, int64_t max_size = 100);
    static Ref<HegelGenerator> packed_float64_arrays(const Ref<HegelGenerator> &elements, int64_t min_size = 0, int64_t max_size = 100);
    static Ref<HegelGenerator> packed_string_arrays(const Ref<HegelGenerator> &elements, int64_t min_size = 0, int64_t max_size = 100);
    static Ref<HegelGenerator> packed_vector2_arrays(const Ref<HegelGenerator> &elements, int64_t min_size = 0, int64_t max_size = 100);
    static Ref<HegelGenerator> packed_vector3_arrays(const Ref<HegelGenerator> &elements, int64_t min_size = 0, int64_t max_size = 100);
    static Ref<HegelGenerator> packed_color_arrays(const Ref<HegelGenerator> &elements, int64_t min_size = 0, int64_t max_size = 100);
    static Ref<HegelGenerator> from_regex(const String &pattern, bool fullmatch = true);
    static Ref<HegelGenerator> emails();
    static Ref<HegelGenerator> urls();
    static Ref<HegelGenerator> domains(int64_t max_length = 255);
    static Ref<HegelGenerator> ip_addresses(int64_t version = 0);
    static Ref<HegelGenerator> uuids(int64_t version = 0);
    static Ref<HegelGenerator> dates(const Dictionary &minimum = Dictionary(), const Dictionary &maximum = Dictionary());
    static Ref<HegelGenerator> times(const Dictionary &minimum = Dictionary(), const Dictionary &maximum = Dictionary(), int64_t precision = 3);
    static Ref<HegelGenerator> datetimes(const Dictionary &minimum = Dictionary(), const Dictionary &maximum = Dictionary(), int64_t precision = 3);
    static Ref<HegelGenerator> recursive(const Ref<HegelGenerator> &leaf, const Callable &branch, int64_t max_depth = 32, int64_t max_leaves = 100);
};

}

#endif
