# ==============================================================================
# ForgeUI Examples Subproject
# ==============================================================================

# 1. Minimal Demo
add_executable(ForgeDemo Demo/main.cpp)
target_link_libraries(ForgeDemo PRIVATE ForgeUI)

# 2. High-Capacity Stress Test (100,000 Elements)
add_executable(ForgeStressTest StressTest/main.cpp)
target_link_libraries(ForgeStressTest PRIVATE ForgeUI)

# Shared GLFW dependency for windowed OpenGL demo and hardware GL benchmark
if(FORGE_ENABLE_OPENGL AND (FORGE_BUILD_WINDOWED_DEMO OR FORGE_BUILD_BENCHMARK))
    enable_language(C)
    include(FetchContent)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(
        glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG        3.4
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(glfw)
endif()

# 3. Interactive Hardware OpenGL 3.3 Windowed Demo
if(FORGE_ENABLE_OPENGL AND FORGE_BUILD_WINDOWED_DEMO)
    add_executable(ForgeWindowedDemo WindowedDemo/main.cpp)
    target_link_libraries(ForgeWindowedDemo PRIVATE ForgeUI glfw)
    if(WIN32)
        target_link_libraries(ForgeWindowedDemo PRIVATE opengl32)
    elseif(UNIX AND NOT APPLE)
        target_link_libraries(ForgeWindowedDemo PRIVATE GL)
    endif()
endif()

# 4. Dear ImGui Head-to-Head Hardware OpenGL 3.3 Comparison Benchmark
if(FORGE_ENABLE_OPENGL AND FORGE_BUILD_BENCHMARK)
    include(FetchContent)
    FetchContent_Declare(
        imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG        v1.91.8
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(imgui)

    add_executable(ForgeBenchmark
        Benchmark/main.cpp
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    )
    target_link_libraries(ForgeBenchmark PRIVATE ForgeUI glfw)
    if(WIN32)
        target_link_libraries(ForgeBenchmark PRIVATE opengl32 psapi)
    elseif(UNIX AND NOT APPLE)
        target_link_libraries(ForgeBenchmark PRIVATE GL)
    endif()
    target_include_directories(ForgeBenchmark PRIVATE
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
    )
endif()
