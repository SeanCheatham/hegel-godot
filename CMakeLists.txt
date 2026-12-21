cmake_minimum_required(VERSION 3.22)
project(hegel_godot VERSION 0.1.3 LANGUAGES CXX)

file(WRITE "${CMAKE_BINARY_DIR}/.gdignore" "")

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
target_link_libraries(hegel_godot PRIVATE godot-cpp hegel_engine)
target_compile_definitions(hegel_godot PRIVATE HEGEL_GODOT_VERSION="${PROJECT_VERSION}")
if(TARGET hegel_engine_build)
    add_dependencies(hegel_godot hegel_engine_build)
endif()
set_target_properties(hegel_godot PROPERTIES
    OUTPUT_NAME "hegel"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/addons/hegel/bin/$<0:>"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/addons/hegel/bin/$<0:>"
    BUILD_RPATH "$<IF:$<PLATFORM_ID:Darwin>,@loader_path,$ORIGIN>"
    INSTALL_RPATH "$<IF:$<PLATFORM_ID:Darwin>,@loader_path,$ORIGIN>"
)
