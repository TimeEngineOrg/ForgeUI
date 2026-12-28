cmake_minimum_required(VERSION 3.20)
project(ForgeUI CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/W4 /permissive- /Zc:__cplusplus)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# ------------------------------------------------------------------------------
# Backend Selection Options (Platform Defaults)
# ------------------------------------------------------------------------------
if(APPLE)
    set(FORGE_DEFAULT_OPENGL OFF)
    set(FORGE_DEFAULT_DX11 OFF)
    set(FORGE_DEFAULT_METAL ON)
elseif(WIN32)
    set(FORGE_DEFAULT_OPENGL OFF)
    set(FORGE_DEFAULT_DX11 ON)
    set(FORGE_DEFAULT_METAL OFF)
else()
    set(FORGE_DEFAULT_OPENGL ON)
    set(FORGE_DEFAULT_DX11 OFF)
    set(FORGE_DEFAULT_METAL OFF)
endif()

option(FORGE_ENABLE_OPENGL "Build OpenGL / OpenGL ES backend" ${FORGE_DEFAULT_OPENGL})
option(FORGE_ENABLE_GLES "Use OpenGL ES 3.0 shader profile by default" OFF)
option(FORGE_ENABLE_DX11 "Build DirectX 11 backend (Windows)" ${FORGE_DEFAULT_DX11})
option(FORGE_ENABLE_METAL "Build Metal backend (macOS)" ${FORGE_DEFAULT_METAL})
option(FORGE_ENABLE_VULKAN "Build Vulkan backend (requires Vulkan SDK)" OFF)
option(FORGE_ENABLE_MULTI_VIEWPORT "Enable opt-in multi-viewport OS window interface" OFF)
option(FORGE_ENABLE_HARFBUZZ "Enable optional HarfBuzz text shaping hook" OFF)

if(APPLE)
    if(FORGE_ENABLE_OPENGL OR FORGE_ENABLE_GLES)
        message(FATAL_ERROR "macOS only supports the Metal backend. OpenGL / OpenGL ES must be OFF.")
    endif()
    if(FORGE_ENABLE_DX11)
        message(FATAL_ERROR "macOS only supports the Metal backend. FORGE_ENABLE_DX11 must be OFF.")
    endif()
    if(FORGE_ENABLE_VULKAN)
        message(FATAL_ERROR "macOS only supports the Metal backend. FORGE_ENABLE_VULKAN must be OFF.")
    endif()
    if(NOT FORGE_ENABLE_METAL)
        message(FATAL_ERROR "macOS requires FORGE_ENABLE_METAL=ON.")
    endif()
    enable_language(OBJCXX)
endif()

if(FORGE_ENABLE_DX11 AND NOT WIN32)
    message(FATAL_ERROR "FORGE_ENABLE_DX11 is only supported on Windows.")
endif()

if(FORGE_ENABLE_METAL AND NOT APPLE)
    message(FATAL_ERROR "FORGE_ENABLE_METAL is only supported on macOS.")
endif()

option(FORGE_VULKAN_USE_VOLK "Use volk + Vulkan-Headers instead of requiring the LunarG Vulkan SDK" OFF)
option(FORGE_VULKAN_HOST_PROVIDES_VOLK "Host target already compiles/links volk.c" OFF)
set(FORGE_VULKAN_HEADERS_DIR "" CACHE PATH "Path to Vulkan-Headers include directory (contains vulkan/vulkan.h)")
set(FORGE_VOLK_DIR "" CACHE PATH "Path to volk directory (contains volk.h and optionally volk.c)")

if(FORGE_ENABLE_VULKAN)
    if(FORGE_VULKAN_USE_VOLK)
        if(NOT FORGE_VULKAN_HEADERS_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/Vulkan-Headers/include/vulkan/vulkan.h")
            set(FORGE_VULKAN_HEADERS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/Vulkan-Headers/include")
        endif()
        if(NOT FORGE_VOLK_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/volk/volk.h")
            set(FORGE_VOLK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/volk")
        endif()
        if(NOT FORGE_VULKAN_HEADERS_DIR OR NOT EXISTS "${FORGE_VULKAN_HEADERS_DIR}/vulkan/vulkan.h")
            message(FATAL_ERROR "FORGE_VULKAN_USE_VOLK=ON requires FORGE_VULKAN_HEADERS_DIR containing vulkan/vulkan.h")
        endif()
        if(NOT FORGE_VOLK_DIR OR NOT EXISTS "${FORGE_VOLK_DIR}/volk.h")
            message(FATAL_ERROR "FORGE_VULKAN_USE_VOLK=ON requires FORGE_VOLK_DIR containing volk.h")
        endif()
    else()
        find_package(Vulkan REQUIRED)
    endif()
endif()

# ------------------------------------------------------------------------------
# Core Library Target
# ------------------------------------------------------------------------------
set(FORGE_SOURCES
    src/Core/ForgeID.cpp
    src/Core/ForgeArena.cpp
    src/Core/ForgeStorage.cpp
    src/Core/ForgeContext.cpp
    src/Core/ForgeDirty.cpp
    src/Core/ForgeAnim.cpp
    src/Core/ForgeGpuAnim.cpp
    src/Core/ForgeNav.cpp
    src/Core/ForgeSignal.cpp
    src/Core/ForgeSemantics.cpp
    src/Core/ForgeJobSystem.cpp
    src/Layout/ForgeLayoutEngine.cpp
    src/Render/ForgeDrawList.cpp
    src/Render/ForgeDrawCache.cpp
    src/Render/ForgeSceneBuffer.cpp
    src/Render/ForgePipelines.cpp
    src/Font/ForgeFont_MSDF.cpp
    src/Font/ForgeDefaultFontData.cpp
    src/Widgets/ForgeWidgets.cpp
    src/Widgets/ForgeEditorWidgets.cpp
    src/HUD/ForgeHUDBlueprint.cpp
    src/Backend/ForgeBackend_CPU.cpp
)

if(FORGE_ENABLE_OPENGL OR FORGE_ENABLE_GLES)
    list(APPEND FORGE_SOURCES src/Backend/ForgeBackend_OpenGL.cpp)
endif()

if(FORGE_ENABLE_DX11)
    list(APPEND FORGE_SOURCES src/Backend/ForgeBackend_DX11.cpp)
endif()

if(FORGE_ENABLE_METAL)
    list(APPEND FORGE_SOURCES src/Backend/ForgeBackend_Metal.mm)
    set_source_files_properties(src/Backend/ForgeBackend_Metal.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
endif()

if(FORGE_ENABLE_VULKAN)
    list(APPEND FORGE_SOURCES src/Backend/ForgeBackend_Vulkan.cpp)
    if(FORGE_VULKAN_USE_VOLK AND NOT FORGE_VULKAN_HOST_PROVIDES_VOLK AND EXISTS "${FORGE_VOLK_DIR}/volk.c")
        list(APPEND FORGE_SOURCES "${FORGE_VOLK_DIR}/volk.c")
    endif()
endif()

add_library(ForgeUI STATIC ${FORGE_SOURCES})
target_include_directories(ForgeUI PUBLIC 
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

if(FORGE_ENABLE_OPENGL OR FORGE_ENABLE_GLES)
    target_compile_definitions(ForgeUI PUBLIC FORGE_HAS_OPENGL=1)
else()
    target_compile_definitions(ForgeUI PUBLIC FORGE_HAS_OPENGL=0)
endif()

if(FORGE_ENABLE_GLES)
    target_compile_definitions(ForgeUI PUBLIC FORGE_HAS_GLES=1)
else()
    target_compile_definitions(ForgeUI PUBLIC FORGE_HAS_GLES=0)
endif()

if(FORGE_ENABLE_DX11)
    target_compile_definitions(ForgeUI PUBLIC FORGE_HAS_DX11=1)
    target_link_libraries(ForgeUI PUBLIC d3d11 dxgi d3dcompiler)
else()
    target_compile_definitions(ForgeUI PUBLIC FORGE_HAS_DX11=0)
endif()

if(FORGE_ENABLE_METAL)
    target_compile_definitions(ForgeUI PUBLIC FORGE_HAS_METAL=1)
    target_link_libraries(ForgeUI PUBLIC "-framework Metal" "-framework Foundation")
else()
    target_compile_definitions(ForgeUI PUBLIC FORGE_HAS_METAL=0)
endif()

if(FORGE_ENABLE_VULKAN)
    target_compile_definitions(ForgeUI PUBLIC FORGE_HAS_VULKAN=1)
    if(FORGE_VULKAN_USE_VOLK)
        target_compile_definitions(ForgeUI PUBLIC FORGE_VULKAN_USE_VOLK=1 VK_NO_PROTOTYPES)
        target_include_directories(ForgeUI PUBLIC "${FORGE_VULKAN_HEADERS_DIR}" "${FORGE_VOLK_DIR}")
    else()
        target_compile_definitions(ForgeUI PUBLIC FORGE_VULKAN_USE_VOLK=0)
        target_link_libraries(ForgeUI PUBLIC Vulkan::Vulkan)
    endif()
else()
    target_compile_definitions(ForgeUI PUBLIC FORGE_HAS_VULKAN=0 FORGE_VULKAN_USE_VOLK=0)
endif()

if(FORGE_ENABLE_MULTI_VIEWPORT)
    target_compile_definitions(ForgeUI PUBLIC FORGE_HAS_MULTI_VIEWPORT=1)
else()
    target_compile_definitions(ForgeUI PUBLIC FORGE_HAS_MULTI_VIEWPORT=0)
endif()

message(STATUS "ForgeUI Backends -> OpenGL: ${FORGE_ENABLE_OPENGL}, GLES: ${FORGE_ENABLE_GLES}, DX11: ${FORGE_ENABLE_DX11}, Metal: ${FORGE_ENABLE_METAL}, Vulkan: ${FORGE_ENABLE_VULKAN}")

# ------------------------------------------------------------------------------
# Monorepo Subprojects & Options
# ------------------------------------------------------------------------------
option(FORGE_BUILD_EXAMPLES "Build example applications" ON)
option(FORGE_BUILD_TESTS "Build ForgeUI unit tests" ON)
option(FORGE_BUILD_WINDOWED_DEMO "Build GLFW hardware OpenGL windowed demo" ${FORGE_DEFAULT_OPENGL})
option(FORGE_BUILD_BENCHMARK "Build Dear ImGui comparison benchmark" OFF)
option(FORGE_BUILD_DX11_DEMO "Build native Win32 DirectX 11 windowed demo" OFF)

if(FORGE_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(FORGE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
