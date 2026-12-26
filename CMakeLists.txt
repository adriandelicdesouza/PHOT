cmake_minimum_required(VERSION 3.24)
project(PHOT VERSION 0.1.0 LANGUAGES C CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "PHOT requires a 64-bit (x64) build environment (CMAKE_SIZEOF_VOID_P=${CMAKE_SIZEOF_VOID_P}).")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(MSVC)
    add_compile_options(/W4 /permissive- /Zc:__cplusplus)
    add_compile_definitions(WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
endif()

include(cmake/deps.cmake)

# Core static library: phot
set(PHOT_SOURCES
    src/logging.cpp
    src/config.cpp
    src/plugin.cpp
    src/lifecycle.cpp
    src/host.cpp
    src/overlay.cpp
    src/d3d11_overlay.cpp
    menu/menu_root.cpp
    menu/tabs/tab_state.cpp
    menu/tabs/tab_motion.cpp
    menu/tabs/tab_telemetry.cpp
)

add_library(phot STATIC ${PHOT_SOURCES})
target_include_directories(phot PUBLIC
    "${CMAKE_SOURCE_DIR}/include"
    "${JSON_INCLUDE_DIR}"
)
target_compile_features(phot PUBLIC cxx_std_20)
target_link_libraries(phot PUBLIC imgui)
if(WIN32)
    target_link_libraries(phot PUBLIC d3d11 dxgi)
endif()

# Reference host application: demo_host
add_executable(demo_host
    app/demo_host.cpp
)
target_compile_features(demo_host PRIVATE cxx_std_20)
target_link_libraries(demo_host PRIVATE phot imgui)
if(WIN32)
    target_link_libraries(demo_host PRIVATE d3d11 dxgi d3dcompiler minhook)
endif()

set_target_properties(demo_host PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}"
    RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_BINARY_DIR}"
)

# Sample plugin shared library: sample_plugin
add_library(sample_plugin SHARED
    plugins/sample_plugin/plugin.cpp
)
target_compile_features(sample_plugin PRIVATE cxx_std_20)
target_link_libraries(sample_plugin PRIVATE phot)

set_target_properties(sample_plugin PROPERTIES
    PREFIX ""
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/plugins"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/plugins"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/plugins"
    RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_BINARY_DIR}/plugins"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
    LIBRARY_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/plugins"
    LIBRARY_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/plugins"
    LIBRARY_OUTPUT_DIRECTORY_RELWITHDEBINFO "${CMAKE_BINARY_DIR}/plugins"
    LIBRARY_OUTPUT_DIRECTORY_MINSIZEREL "${CMAKE_BINARY_DIR}/plugins"
)

add_custom_command(TARGET sample_plugin POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/plugins/sample_plugin"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/plugins/sample_plugin/manifest.json"
        "${CMAKE_BINARY_DIR}/plugins/sample_plugin/manifest.json"
    COMMENT "Copying sample_plugin manifest.json to build/plugins/sample_plugin/"
)
