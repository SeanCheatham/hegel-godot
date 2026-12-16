set(HEGEL_VERSION "0.53.7" CACHE STRING "Pinned libhegel version")
set(HEGEL_ROOT "" CACHE PATH "Path to a Hegel monorepo checkout")
set(HEGEL_LIBRARY "" CACHE FILEPATH "Path to an existing libhegel shared library")
set(HEGEL_INCLUDE_DIR "" CACHE PATH "Directory containing hegel.h")
set(HEGEL_IMPLIB "" CACHE FILEPATH "Windows import library for libhegel")
option(HEGEL_BUILD_ENGINE "Build libhegel from source" OFF)

function(hegel_download asset hash output)
    set(url "https://github.com/hegeldev/hegel/releases/download/libhegel/${HEGEL_VERSION}/${asset}")
    file(DOWNLOAD "${url}" "${output}" EXPECTED_HASH "SHA256=${hash}" STATUS download_status)
    list(GET download_status 0 download_code)
    if(NOT download_code EQUAL 0)
        list(GET download_status 1 download_message)
        message(FATAL_ERROR "Download ${asset}: ${download_message}")
    endif()
endfunction()

if(NOT HEGEL_LIBRARY AND NOT HEGEL_BUILD_ENGINE AND NOT HEGEL_ROOT)
    set(download_dir "${CMAKE_BINARY_DIR}/libhegel-${HEGEL_VERSION}")
    file(MAKE_DIRECTORY "${download_dir}/include")
    if(NOT HEGEL_INCLUDE_DIR)
        hegel_download("hegel.h" "4ddd44a5dea2b1770e35869b75af0dd5faa5341eb6f6fd06fa71141234f1118e" "${download_dir}/include/hegel.h")
        set(HEGEL_INCLUDE_DIR "${download_dir}/include")
    endif()

    string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" processor)
    if(processor MATCHES "^(arm64|aarch64)$")
        set(architecture "arm64")
    elseif(processor MATCHES "^(x86_64|amd64)$")
        set(architecture "amd64")
    else()
        message(FATAL_ERROR "No prebuilt libhegel for ${CMAKE_SYSTEM_PROCESSOR}. Set HEGEL_BUILD_ENGINE=ON")
    endif()

    if(APPLE)
        if(NOT architecture STREQUAL "arm64")
            message(FATAL_ERROR "This libhegel release has no macOS Intel binary. Set HEGEL_BUILD_ENGINE=ON")
        endif()
        set(asset "libhegel-darwin-arm64.dylib")
        set(hash "2f9fb57b0978d35dc50f9c92068d1107d8ed87d0da06be2154590a3ad0083821")
        set(library_name "libhegel_c.dylib")
    elseif(UNIX)
        set(asset "libhegel-linux-${architecture}.so")
        if(architecture STREQUAL "arm64")
            set(hash "e1a82d5a8eefe73f423851f74c69368e5f146b18eac8f2d44abb9189c80d04a1")
        else()
            set(hash "765bdc34e5155bf09ccd73dd66c984c126d5a46a336a76e9d5f0f0deedb4d770")
        endif()
        set(library_name "libhegel_c.so")
    elseif(WIN32)
        set(asset "libhegel-windows-${architecture}.dll")
        if(architecture STREQUAL "arm64")
            set(hash "0116bb88f6abd6966ff21902bfa910c267c8a75097ef5c049faf0bbd2d0b5de6")
            set(implib_hash "91ab75bf7babbcee68c6a773dfe15e536dd077654fb3dfa171aa5ea02b4bc4ea")
        else()
            set(hash "3cc91fe9b5ab2af098fe45fedfd5854db06f54e55f1b85447bccc27b5011c7c7")
            set(implib_hash "44652fa40c6ec0d44cd807a34a938217ef64399be99ff031ef69dbc5b9d93d09")
        endif()
        set(library_name "hegel_c.dll")
        hegel_download("libhegel-windows-${architecture}.lib" "${implib_hash}" "${download_dir}/hegel_c.lib")
        set(HEGEL_IMPLIB "${download_dir}/hegel_c.lib")
    else()
        message(FATAL_ERROR "Unsupported platform for libhegel")
    endif()
    hegel_download("${asset}" "${hash}" "${download_dir}/${library_name}")
    set(HEGEL_LIBRARY "${download_dir}/${library_name}")
endif()

if(NOT HEGEL_LIBRARY)
    if(NOT HEGEL_ROOT)
        FetchContent_Declare(
            hegel_source
            GIT_REPOSITORY https://github.com/hegeldev/hegel.git
            GIT_TAG "libhegel/${HEGEL_VERSION}"
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(hegel_source)
        set(HEGEL_ROOT "${hegel_source_SOURCE_DIR}")
    endif()
    find_program(CARGO_EXECUTABLE cargo REQUIRED)
    if(APPLE)
        set(library_name "libhegel_c.dylib")
    elseif(UNIX)
        set(library_name "libhegel_c.so")
    elseif(WIN32)
        set(library_name "hegel_c.dll")
    endif()
    set(engine_target_dir "${CMAKE_BINARY_DIR}/hegel-target")
    set(HEGEL_LIBRARY "${engine_target_dir}/release/${library_name}")
    if(WIN32)
        set(HEGEL_IMPLIB "${engine_target_dir}/release/hegel_c.dll.lib")
    endif()
    add_custom_target(hegel_engine_build
        COMMAND "${CARGO_EXECUTABLE}" build --release -p hegeltest-c
                --manifest-path "${HEGEL_ROOT}/Cargo.toml" --target-dir "${engine_target_dir}"
        BYPRODUCTS "${HEGEL_LIBRARY}" ${HEGEL_IMPLIB}
    )
endif()

if(NOT HEGEL_INCLUDE_DIR)
    set(HEGEL_INCLUDE_DIR "${HEGEL_ROOT}/libhegel/include")
endif()
if(NOT EXISTS "${HEGEL_INCLUDE_DIR}/hegel.h")
    message(FATAL_ERROR "hegel.h was not found in HEGEL_INCLUDE_DIR")
endif()

set(HEGEL_BUNDLE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/addons/hegel/bin")
file(MAKE_DIRECTORY "${HEGEL_BUNDLE_DIR}")
get_filename_component(library_name "${HEGEL_LIBRARY}" NAME)
set(bundled_library "${HEGEL_BUNDLE_DIR}/${library_name}")
if(APPLE)
    add_custom_command(
        OUTPUT "${bundled_library}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${HEGEL_LIBRARY}" "${bundled_library}"
        COMMAND install_name_tool -id "@rpath/${library_name}" "${bundled_library}"
        DEPENDS "${HEGEL_LIBRARY}"
    )
else()
    add_custom_command(
        OUTPUT "${bundled_library}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${HEGEL_LIBRARY}" "${bundled_library}"
        DEPENDS "${HEGEL_LIBRARY}"
    )
endif()
add_custom_target(hegel_engine_bundle DEPENDS "${bundled_library}")
if(TARGET hegel_engine_build)
    add_dependencies(hegel_engine_bundle hegel_engine_build)
endif()

add_library(hegel_engine SHARED IMPORTED GLOBAL)
set_target_properties(hegel_engine PROPERTIES
    IMPORTED_LOCATION "${bundled_library}"
    IMPORTED_IMPLIB "${HEGEL_IMPLIB}"
)
target_include_directories(hegel_engine INTERFACE "${HEGEL_INCLUDE_DIR}")
