cmake_minimum_required(VERSION 3.15)

# Set output directory for executables
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/../bin)

# CLI Demo executable
add_executable(spherical_tiling_demo
    demo.cpp
)
target_link_libraries(spherical_tiling_demo PRIVATE
    geometric
)

add_executable(spherical_tiling_pareto projection_pareto.cpp)
target_link_libraries(spherical_tiling_pareto PRIVATE geometric)

if(SPHERICAL_TILING_BUILD_GUI)
    find_package(glfw3 REQUIRED)

    add_executable(spherical_tiling_gui
        gui_main.cpp
        ${CMAKE_SOURCE_DIR}/third_party/imgui/imgui.cpp
        ${CMAKE_SOURCE_DIR}/third_party/imgui/imgui_draw.cpp
        ${CMAKE_SOURCE_DIR}/third_party/imgui/imgui_tables.cpp
        ${CMAKE_SOURCE_DIR}/third_party/imgui/imgui_widgets.cpp
        ${CMAKE_SOURCE_DIR}/third_party/imgui/backends/imgui_impl_glfw.cpp
        ${CMAKE_SOURCE_DIR}/third_party/imgui/backends/imgui_impl_opengl3.cpp
    )
    target_compile_definitions(spherical_tiling_gui PRIVATE IMGUI_IMPL_OPENGL_LOADER_GLAD)
    target_include_directories(spherical_tiling_gui PRIVATE
        ${CMAKE_SOURCE_DIR}/third_party/imgui
        ${CMAKE_SOURCE_DIR}/third_party/imgui/backends
    )
    target_link_libraries(spherical_tiling_gui PRIVATE
        geometric
        map_render
        glfw
    )
endif()
