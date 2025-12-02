cmake_minimum_required(VERSION 3.12)
project(opengl_project)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

add_definitions(-D GLM_ENABLE_EXPERIMENTAL)

add_subdirectory(./glfw/)

find_package(OpenGL REQUIRED)

file(GLOB SOURCES *.cpp *.c)

file(GLOB_RECURSE HEADERS *.h *.hpp)

add_executable(sandbox
  ${SOURCES}
  ${HEADERS}
  include/src/glad.c
)

# include_directories(
#     external/glfw/include/
#     external/glm/
#     external/glew/include/
#     .
# )

target_include_directories(sandbox PUBLIC
    external/glfw/include/
    external/glm/
    # external/glew/include/
    ${CMAKE_CURRENT_SOURCE_DIR}
    include
)

set(ALL_LIBS
    ${OPENGL_LIBRARY}
    glfw
    # GLEW
)

target_link_libraries(sandbox
    ${ALL_LIBS}
)
