cmake_minimum_required(VERSION 3.20)
project(XingzhePC LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (MSVC)
    add_compile_options(/EHsc)
endif()

# Dependencies
add_subdirectory(deps/GPG)

# Main Executable (Windows GUI subsystem - no console window)
add_executable(xingzhe_pc WIN32
    src/main.cpp
    src/main/Aim.cpp
    src/main/Engine.cpp
    src/main/memory/Reader.cpp
    src/main/render/Projector.cpp
    src/main/render/Overlay.cpp
    src/main/render/Menu.cpp
    src/main/Resource.rc
)

if (MSVC)
    target_link_options(xingzhe_pc PRIVATE
        /ENTRY:mainCRTStartup
    )
endif()

target_include_directories(xingzhe_pc PRIVATE
    src
)

target_compile_definitions(xingzhe_pc PRIVATE
    UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
)

target_link_libraries(xingzhe_pc PRIVATE
    gpg
)
