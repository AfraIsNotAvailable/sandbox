cmake_minimum_required(VERSION 3.12)
project(opengl_project)

# --- Settings ---
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

add_definitions(-D GLM_ENABLE_EXPERIMENTAL)

# --- Dependencies ---
add_subdirectory(./glfw/)
find_package(OpenGL REQUIRED)

# --- ImGui Setup (Crucial Step) ---
# We specifically list the ImGui files we need. GLOB doesn't work well here.
set(IMGUI_DIR "imgui") # Name of your symlinked folder
set(IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    # The Backends (needed for GLFW and OpenGL3)
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

# --- Source Files ---
# Now looking inside the 'src' folder instead of root
file(GLOB SOURCES "src/*.cpp" "src/*.c")

# Now looking inside the 'headers' folder
file(GLOB HEADERS "headers/*.hpp" "headers/*.h")

# Output binaries to the root of the project
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR})

# --- Executable ---
add_executable(sandbox
    ${SOURCES}
    ${HEADERS}
    ${IMGUI_SOURCES}    # Add ImGui sources to the build
    include/src/glad.c  # Keep your GLAD loader
)

# --- Include Directories ---
target_include_directories(sandbox PUBLIC
    external/glfw/include/
    external/glm/
    ${CMAKE_CURRENT_SOURCE_DIR}/headers  # Add your new headers folder
    ${CMAKE_CURRENT_SOURCE_DIR}/include  # For glad/glad.h
    ${IMGUI_DIR}                         # For imgui.h
    ${IMGUI_DIR}/backends                # For imgui_impl_glfw.h
)

# --- Linking ---
set(ALL_LIBS
    ${OPENGL_LIBRARY}
    glfw
    ${CMAKE_DL_LIBS} # Needed for GLAD/ImGui on some Linux systems
)

target_link_libraries(sandbox
    ${ALL_LIBS}
)