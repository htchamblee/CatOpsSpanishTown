cmake_minimum_required(VERSION 3.16)
project(CatOpsSpanishTown VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# ---- Dependencies -----------------------------------------------------------
find_package(Vulkan REQUIRED)

# GLFW: prefer its CMake package, fall back to pkg-config.
find_package(glfw3 3.3 QUIET)
if(TARGET glfw)
    set(CATOPS_GLFW glfw)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(GLFW3 REQUIRED IMPORTED_TARGET glfw3)
    set(CATOPS_GLFW PkgConfig::GLFW3)
endif()

# GLM is header-only; accept either its CMake package or a plain include dir.
find_package(glm QUIET)
if(NOT TARGET glm::glm)
    find_path(GLM_INCLUDE_DIR glm/glm.hpp REQUIRED)
    add_library(glm::glm INTERFACE IMPORTED)
    set_target_properties(glm::glm PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${GLM_INCLUDE_DIR}")
endif()

# ---- Shaders ----------------------------------------------------------------
# GLSL -> SPIR-V embedded as C arrays. If glslangValidator is installed the
# headers are regenerated from shaders/*.vert|frag at build time; otherwise the
# pre-generated copies in shaders/prebuilt/ are used.
find_program(GLSLANG_VALIDATOR NAMES glslangValidator glslang)
set(SHADER_SOURCES
    ${CMAKE_SOURCE_DIR}/shaders/world.vert
    ${CMAKE_SOURCE_DIR}/shaders/world.frag)
if(GLSLANG_VALIDATOR)
    set(SHADER_INCLUDE_DIR ${CMAKE_BINARY_DIR}/generated)
    file(MAKE_DIRECTORY ${SHADER_INCLUDE_DIR})
    set(SHADER_HEADERS "")
    foreach(src ${SHADER_SOURCES})
        get_filename_component(name ${src} NAME)
        string(REPLACE "." "_" var ${name})
        set(out ${SHADER_INCLUDE_DIR}/${var}.h)
        add_custom_command(
            OUTPUT ${out}
            COMMAND ${GLSLANG_VALIDATOR} -V --vn shader_${var} -o ${out} ${src}
            DEPENDS ${src}
            COMMENT "Compiling shader ${name}")
        list(APPEND SHADER_HEADERS ${out})
    endforeach()
    add_custom_target(catops_shaders DEPENDS ${SHADER_HEADERS})
    message(STATUS "CatOps: compiling shaders with ${GLSLANG_VALIDATOR}")
else()
    set(SHADER_INCLUDE_DIR ${CMAKE_SOURCE_DIR}/shaders/prebuilt)
    message(STATUS "CatOps: glslangValidator not found - using pre-built SPIR-V in shaders/prebuilt")
endif()

# ---- Executable -------------------------------------------------------------
add_executable(catops
    src/main.cpp
    src/game.cpp
    src/renderer.cpp
    src/input.cpp
    src/camera.cpp
    src/mesh.cpp
    src/text.cpp
    src/world.cpp
    src/west_end.cpp
    src/grocery.cpp
    src/people.cpp
    src/player.cpp
    src/cat_model.cpp
    src/inventory.cpp
    src/effects.cpp
    src/npc.cpp
    src/cats.cpp
    src/bike.cpp
    src/scene.cpp
    src/neighborhood.cpp
    src/capitol.cpp)
target_include_directories(catops PRIVATE src ${SHADER_INCLUDE_DIR})
target_link_libraries(catops PRIVATE Vulkan::Vulkan ${CATOPS_GLFW} glm::glm)
target_compile_definitions(catops PRIVATE GLM_FORCE_DEPTH_ZERO_TO_ONE GLM_FORCE_RADIANS)
if(TARGET catops_shaders)
    add_dependencies(catops catops_shaders)
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(catops PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
endif()
