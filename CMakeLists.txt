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

set(HEGEL_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../hegel" CACHE PATH "Path to a Hegel monorepo checkout")
set(HEGEL_LIBRARY "" CACHE FILEPATH "Path to a built libhegel shared library")

if(NOT HEGEL_LIBRARY)
    if(APPLE)
        set(_hegel_name "libhegel_c.dylib")
    elseif(UNIX)
        set(_hegel_name "libhegel_c.so")
    else()
        message(FATAL_ERROR "Set HEGEL_LIBRARY to hegel_c.dll and supply its import library")
    endif()
    set(HEGEL_LIBRARY "${HEGEL_ROOT}/target/release/${_hegel_name}")
endif()

if(NOT EXISTS "${HEGEL_LIBRARY}")
    message(FATAL_ERROR "Build libhegel with cargo build --release -p hegeltest-c in HEGEL_ROOT, or set HEGEL_LIBRARY")
endif()

add_library(hegel_engine SHARED IMPORTED GLOBAL)
set_target_properties(hegel_engine PROPERTIES IMPORTED_LOCATION "${HEGEL_LIBRARY}")
target_include_directories(hegel_engine INTERFACE "${HEGEL_ROOT}/libhegel/include")

file(MAKE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/addons/hegel/bin")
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
target_include_directories(hegel_godot PRIVATE "${HEGEL_ROOT}/libhegel/include")
set_target_properties(hegel_godot PROPERTIES
    OUTPUT_NAME "hegel_godot"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/addons/hegel/bin"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/addons/hegel/bin"
    BUILD_RPATH "$<IF:$<PLATFORM_ID:Darwin>,@loader_path,$ORIGIN>"
    INSTALL_RPATH "$<IF:$<PLATFORM_ID:Darwin>,@loader_path,$ORIGIN>"
)

get_filename_component(_hegel_library_name "${HEGEL_LIBRARY}" NAME)
add_custom_command(TARGET hegel_godot POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${HEGEL_LIBRARY}" "${CMAKE_CURRENT_SOURCE_DIR}/addons/hegel/bin/${_hegel_library_name}"
)
if(APPLE)
    execute_process(
        COMMAND otool -D "${HEGEL_LIBRARY}"
        OUTPUT_VARIABLE _hegel_otool_output
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    string(REPLACE "\n" ";" _hegel_otool_lines "${_hegel_otool_output}")
    list(GET _hegel_otool_lines -1 _hegel_install_name)
    add_custom_command(TARGET hegel_godot POST_BUILD
        COMMAND install_name_tool -id "@rpath/${_hegel_library_name}" "${CMAKE_CURRENT_SOURCE_DIR}/addons/hegel/bin/${_hegel_library_name}"
        COMMAND install_name_tool -change "${_hegel_install_name}" "@rpath/${_hegel_library_name}" "$<TARGET_FILE:hegel_godot>"
    )
endif()
