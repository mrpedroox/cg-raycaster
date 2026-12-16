cmake_minimum_required(VERSION 3.16)

project(cg_raycaster VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(CG_BUILD_GUI "Build interactive GLFW + OpenGL3 + Dear ImGui frontend (M4)" OFF)
option(CG_BUILD_TESTS "Build unit tests" ON)

find_package(OpenMP)

# ==============================================================================
# Biblioteca central do motor (cg_core) — 100% independente de GUI
# Lista de fontes mantida em ordem alfabética (1 por linha) para evitar conflitos
# ==============================================================================
set(CG_CORE_SOURCES
    src/camera/Camera.cpp
    src/geometry/BoundedPlane.cpp
    src/geometry/CompositeObject.cpp
    src/geometry/Cone.cpp
    src/geometry/Cylinder.cpp
    src/geometry/Mesh.cpp
    src/geometry/MeshBuilder.cpp
    src/geometry/Object3D.cpp
    src/geometry/Sphere.cpp
    src/geometry/Triangle.cpp
    src/io/ImageWriter.cpp
    src/io/ObjLoader.cpp
    src/math/Mat4.cpp
    src/render/ImageBuffer.cpp
    src/scene/Scene.cpp
    src/transform/Transform.cpp
)

add_library(cg_core STATIC ${CG_CORE_SOURCES})

target_include_directories(cg_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/external/stb
)

target_compile_definitions(cg_core
    PUBLIC
        CG_ASSETS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)

if(OpenMP_CXX_FOUND)
    target_link_libraries(cg_core PUBLIC OpenMP::OpenMP_CXX)
endif()

if(MSVC)
    target_compile_options(cg_core PUBLIC /W4)
else()
    target_compile_options(cg_core PUBLIC -Wall -Wextra -Wpedantic)
endif()

# ==============================================================================
# Executável CLI (obrigatório, headless)
# ==============================================================================
add_executable(raycaster_cli apps/main_cli.cpp)
target_link_libraries(raycaster_cli PRIVATE cg_core)

# ==============================================================================
# Executável GUI opcional (Marco M4: GLFW + OpenGL3 + Dear ImGui via FetchContent)
# ==============================================================================
if(CG_BUILD_GUI)
    message(STATUS "CG_BUILD_GUI=ON: suporte a GLFW + OpenGL3 + Dear ImGui sera habilitado no Marco M4.")
    # include(FetchContent)
    # FetchContent_Declare(glfw ...)
    # FetchContent_Declare(imgui ...)
endif()

# ==============================================================================
# Testes unitários (CTest)
# ==============================================================================
if(CG_BUILD_TESTS)
    enable_testing()

    add_executable(test_vec3 tests/test_vec3.cpp)
    target_link_libraries(test_vec3 PRIVATE cg_core)
    add_test(NAME test_vec3 COMMAND test_vec3)

    add_executable(test_math tests/test_math.cpp)
    target_link_libraries(test_math PRIVATE cg_core)
    add_test(NAME test_math COMMAND test_math)

    add_executable(test_intersections tests/test_intersections.cpp)
    target_link_libraries(test_intersections PRIVATE cg_core)
    add_test(NAME test_intersections COMMAND test_intersections)
endif()

