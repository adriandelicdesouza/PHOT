# PHOT third-party dependency targets

set(IMGUI_DIR "${CMAKE_SOURCE_DIR}/external/imgui")
set(JSON_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/external/json/single_include")
set(MINHOOK_DIR "${CMAKE_SOURCE_DIR}/external/minhook")

if(NOT EXISTS "${IMGUI_DIR}/imgui.cpp")
    message(FATAL_ERROR "Dear ImGui submodule not found at ${IMGUI_DIR}. Run: git submodule update --init --recursive")
endif()

if(NOT EXISTS "${JSON_INCLUDE_DIR}/nlohmann/json.hpp")
    message(FATAL_ERROR "nlohmann/json submodule not found at ${JSON_INCLUDE_DIR}. Run: git submodule update --init --recursive")
endif()

set(IMGUI_SOURCES
    "${IMGUI_DIR}/imgui.cpp"
    "${IMGUI_DIR}/imgui_draw.cpp"
    "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp"
)

if(WIN32)
    list(APPEND IMGUI_SOURCES
        "${IMGUI_DIR}/backends/imgui_impl_win32.cpp"
        "${IMGUI_DIR}/backends/imgui_impl_dx11.cpp"
    )
endif()

add_library(imgui STATIC ${IMGUI_SOURCES})
target_include_directories(imgui PUBLIC
    "${IMGUI_DIR}"
    "${IMGUI_DIR}/backends"
)
target_compile_features(imgui PUBLIC cxx_std_20)
if(WIN32)
    target_link_libraries(imgui PUBLIC d3d11 dxgi)
endif()

if(WIN32)
    if(NOT EXISTS "${MINHOOK_DIR}/include/MinHook.h")
        message(FATAL_ERROR "MinHook submodule not found at ${MINHOOK_DIR}. Run: git submodule update --init --recursive")
    endif()

    add_library(minhook STATIC
        "${MINHOOK_DIR}/src/buffer.c"
        "${MINHOOK_DIR}/src/hook.c"
        "${MINHOOK_DIR}/src/trampoline.c"
        "${MINHOOK_DIR}/src/hde/hde64.c"
    )
    target_include_directories(minhook
        PUBLIC  "${MINHOOK_DIR}/include"
        PRIVATE "${MINHOOK_DIR}/src" "${MINHOOK_DIR}/src/hde"
    )
endif()
