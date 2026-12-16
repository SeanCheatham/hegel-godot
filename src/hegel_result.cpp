#include "hegel_result.h"

#include <godot_cpp/core/class_db.hpp>

using namespace godot;

void HegelResult::_bind_methods() {
    ClassDB::bind_method(D_METHOD("passed"), &HegelResult::passed);
    ClassDB::bind_method(D_METHOD("get_status"), &HegelResult::get_status);
    ClassDB::bind_method(D_METHOD("get_message"), &HegelResult::get_message);
    ClassDB::bind_method(D_METHOD("get_output"), &HegelResult::get_output);
    ClassDB::bind_method(D_METHOD("get_failures"), &HegelResult::get_failures);
    ClassDB::bind_method(D_METHOD("get_reproduction_blobs"), &HegelResult::get_reproduction_blobs);

    BIND_CONSTANT(PASSED);
    BIND_CONSTANT(FAILED);
    BIND_CONSTANT(ERROR);

    ADD_PROPERTY(PropertyInfo(Variant::INT, "status"), "", "get_status");
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "message"), "", "get_message");
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "output"), "", "get_output");
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "failures"), "", "get_failures");
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "reproduction_blobs"), "", "get_reproduction_blobs");
}

bool HegelResult::passed() const {
    return status == 0;
}

int HegelResult::get_status() const {
    return status;
}

String HegelResult::get_message() const {
    return message;
}

String HegelResult::get_output() const {
    return output;
}

Array HegelResult::get_failures() const {
    return failures;
}

PackedStringArray HegelResult::get_reproduction_blobs() const {
    PackedStringArray blobs;
    for (int i = 0; i < failures.size(); i++) {
        Dictionary failure = failures[i];
        String blob = failure.get("blob", "");
        if (!blob.is_empty()) {
            blobs.append(blob);
        }
    }
    return blobs;
}

void HegelResult::set_result(int p_status, const String &p_message, const String &p_output, const Array &p_failures) {
    status = p_status;
    message = p_message;
    output = p_output;
    failures = p_failures;
}
