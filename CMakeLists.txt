cmake_minimum_required(VERSION 3.16)
project(Renderer LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

include(FetchContent)

# ---- GLFW (window + input + GL context) ----
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
  glfw
  GIT_REPOSITORY https://github.com/glfw/glfw.git
  GIT_TAG 3.4
)

# ---- glm (math: vec/mat/transforms) ----
FetchContent_Declare(
  glm
  GIT_REPOSITORY https://github.com/g-truc/glm.git
  GIT_TAG 1.0.1
)

# ---- GLAD2 (OpenGL function loader) ----
FetchContent_Declare(
  glad
  GIT_REPOSITORY https://github.com/Dav1dde/glad.git
  GIT_TAG v2.0.8
  SOURCE_SUBDIR cmake
)

# ---- tinyobjloader (OBJ model loading) ----
FetchContent_Declare(
  tinyobjloader
  GIT_REPOSITORY https://github.com/tinyobjloader/tinyobjloader.git
  GIT_TAG v2.0.0rc13
)

FetchContent_MakeAvailable(glfw glm glad tinyobjloader)

# Generate a GL 3.3 core loader target named "glad_gl_core_33"
glad_add_library(glad_gl_core_33 STATIC API gl:core=3.3)

add_executable(renderer
  src/main.cpp
  src/shader.cpp
  src/mesh.cpp
  src/model_loader.cpp
  src/shadow_map.cpp
  src/ibl.cpp
  src/gbuffer.cpp
  src/bloom.cpp
)

target_link_libraries(renderer PRIVATE glfw glm::glm glad_gl_core_33 tinyobjloader)

# MSVC: treat source files as UTF-8 (avoids C4819 on non-Latin code pages).
if(MSVC)
  target_compile_options(renderer PRIVATE /utf-8)
endif()

# Let the program find the shaders directory at runtime (dev convenience).
target_compile_definitions(renderer PRIVATE
  SHADER_DIR="${CMAKE_CURRENT_SOURCE_DIR}/shaders"
)
