cmake_minimum_required(VERSION 3.20)
project(gpg LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (MSVC)
    add_compile_options(/EHsc /W4 /permissive-)
endif()

# Embedded ImGUI dependency
add_subdirectory(deps/ImGUI)

add_library(gpg STATIC
    # Public & Interface
    src/system/AppBuilder.cpp
    src/system/Context.cpp
    src/system/Runtime.cpp

    # Core Memory & Introspection
    src/core/Emulator.cpp
    src/core/Paging.cpp
    src/core/Process.cpp
    src/core/Module.cpp

    # Render & Overlay
    src/render/AppWindow.cpp
    src/render/OverlayWindow.cpp
    src/render/RenderDevice.cpp
    src/render/RenderSurface.cpp
    src/render/RenderSystem.cpp
    src/render/Tracker.cpp
)

target_include_directories(gpg
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/deps/ImGUI
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/deps/ImGUI/backends
)

target_compile_definitions(gpg
    PUBLIC
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
)

target_link_libraries(gpg
    PUBLIC
        psapi
        imgui
    PRIVATE
        d3d11
        dxgi
        dwmapi
)
