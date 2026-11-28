cmake_minimum_required(VERSION 3.15)

# GLAD is C
set(GLAD_SRC ${CMAKE_SOURCE_DIR}/third_party/glad/src/gl.c)
set_source_files_properties(${GLAD_SRC} PROPERTIES LANGUAGE C)

add_library(map_render
    src/camera.cpp
    src/hex_patch.cpp
    src/map_renderer.cpp
    src/mesh_renderer.cpp
    src/raster_image.cpp
    ${GLAD_SRC}
)
add_library(visualization ALIAS map_render)

# C++ standard & warnings
set_target_properties(map_render PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
if (MSVC)
  target_compile_options(map_render PRIVATE /W4 /permissive-)
else()
  target_compile_options(map_render PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Public includes for consumers
target_include_directories(map_render PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/third_party/glad/include
    ${CMAKE_SOURCE_DIR}/third_party/stb
)

# Dependencies
find_package(Eigen3 REQUIRED)
find_package(glm REQUIRED)
find_package(OpenGL REQUIRED)   # needed on Windows/Linux for gl symbols

# Link order: glad before OpenGL can help on some toolchains
target_link_libraries(map_render PUBLIC
    geometric               # your model target (ensure it exists elsewhere)
    Eigen3::Eigen
    glm::glm
    OpenGL::GL
    ${CMAKE_DL_LIBS}        # dlopen on Linux; harmless elsewhere
)
