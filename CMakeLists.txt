cmake_minimum_required(VERSION 3.22)
project(hegel_godot VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(
    godot-cpp
    GIT_REPOSITORY https://github.com/godotengine/godot-cpp.git
    GIT_TAG godot-4.5-stable
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(godot-cpp)
include(cmake/hegel_engine.cmake)

add_library(hegel_godot SHARED
    src/hegel_api.cpp
    src/hegel_error_logger.cpp
    src/hegel_generator.cpp
    src/hegel_result.cpp
    src/hegel_run.cpp
    src/hegel_test_case.cpp
    src/register_types.cpp
)
add_dependencies(hegel_godot hegel_engine_bundle)
target_link_libraries(hegel_godot PRIVATE godot-cpp hegel_engine)
set_target_properties(hegel_godot PROPERTIES
    OUTPUT_NAME "hegel_godot"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/addons/hegel/bin"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/addons/hegel/bin"
    BUILD_RPATH "$<IF:$<PLATFORM_ID:Darwin>,@loader_path,$ORIGIN>"
    INSTALL_RPATH "$<IF:$<PLATFORM_ID:Darwin>,@loader_path,$ORIGIN>"
)
