#include "register_types.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/defs.hpp>

#include "hegel_api.h"
#include "hegel_error_logger.h"
#include "hegel_generator.h"
#include "hegel_result.h"
#include "hegel_run.h"
#include "hegel_test_case.h"

using namespace godot;

void initialize_hegel_module(ModuleInitializationLevel level) {
    if (level != MODULE_INITIALIZATION_LEVEL_SCENE) {
        return;
    }
    ClassDB::register_internal_class<HegelErrorLogger>();
    ClassDB::register_class<HegelGenerator>();
    ClassDB::register_class<HegelTestCase>();
    ClassDB::register_class<HegelResult>();
    ClassDB::register_class<HegelRun>();
    ClassDB::register_class<Hegel>();
}

void uninitialize_hegel_module(ModuleInitializationLevel level) {
    if (level != MODULE_INITIALIZATION_LEVEL_SCENE) {
        return;
    }
    HegelGenerator::shutdown();
}

extern "C" GDExtensionBool GDE_EXPORT hegel_godot_init(
        GDExtensionInterfaceGetProcAddress get_proc_address,
        GDExtensionClassLibraryPtr library,
        GDExtensionInitialization *initialization) {
    GDExtensionBinding::InitObject init_obj(get_proc_address, library, initialization);
    init_obj.register_initializer(initialize_hegel_module);
    init_obj.register_terminator(uninitialize_hegel_module);
    init_obj.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
    return init_obj.init();
}
