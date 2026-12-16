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
    src/camera/CameraPresets.cpp
    src/geometry/BoundedPlane.cpp
    src/geometry/CompositeObject.cpp
    src/geometry/Cone.cpp
    src/geometry/Cylinder.cpp
    src/geometry/Mesh.cpp
    src/geometry/MeshBuilder.cpp
    src/geometry/Object3D.cpp
    src/geometry/Sphere.cpp
    src/geometry/Triangle.cpp
    src/io/ImageTexture.cpp
    src/io/ImageWriter.cpp
    src/io/ObjLoader.cpp
    src/math/Mat4.cpp
    src/picking/Picker.cpp
    src/render/ImageBuffer.cpp
    src/render/PhongShader.cpp
    src/render/Renderer.cpp
    src/scene/DirectionalLight.cpp
    src/scene/PointLight.cpp
    src/scene/Scene.cpp
    src/scene/SpotLight.cpp
    src/scene/TestScenes.cpp
    src/scene/Texture.cpp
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
    include(FetchContent)
    find_package(OpenGL REQUIRED)

    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(
        glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG        3.4
    )
    FetchContent_Declare(
        imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG        v1.91.5
    )
    FetchContent_MakeAvailable(glfw imgui)

    add_library(imgui_lib STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
    )
    target_include_directories(imgui_lib PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
    )
    target_link_libraries(imgui_lib PUBLIC glfw OpenGL::GL)

    add_executable(raycaster_gui
        src/ui/GuiApp.cpp
        apps/main_gui.cpp
    )
    target_link_libraries(raycaster_gui PRIVATE cg_core imgui_lib glfw OpenGL::GL)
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

    add_executable(test_octant_validation tests/test_octant_validation.cpp)
    target_link_libraries(test_octant_validation PRIVATE cg_core)
    add_test(NAME test_octant_validation COMMAND test_octant_validation)

    add_executable(test_camera_picker tests/test_camera_picker.cpp)
    target_link_libraries(test_camera_picker PRIVATE cg_core)
    add_test(NAME test_camera_picker COMMAND test_camera_picker)
endif()

