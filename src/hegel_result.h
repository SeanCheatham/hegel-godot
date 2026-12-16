#ifndef HEGEL_RESULT_H
#define HEGEL_RESULT_H

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

namespace godot {

class HegelResult : public RefCounted {
    GDCLASS(HegelResult, RefCounted)

public:
    enum Status {
        PASSED = 0,
        FAILED = 1,
        ERROR = 2,
    };

private:
    int status = ERROR;
    String message;
    String output;
    Array failures;

protected:
    static void _bind_methods();

public:
    bool passed() const;
    int get_status() const;
    String get_message() const;
    String get_output() const;
    Array get_failures() const;
    PackedStringArray get_reproduction_blobs() const;

    void set_result(int p_status, const String &p_message, const String &p_output, const Array &p_failures);
};

}

#endif
