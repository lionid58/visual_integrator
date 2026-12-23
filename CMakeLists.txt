cmake_minimum_required(VERSION 3.25)
project(visual_integrator VERSION 0.1.0 LANGUAGES CXX)

option(VISUAL_INTEGRATOR_BUILD_TESTS "Build unit tests" ON)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Eigen3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(muparser CONFIG REQUIRED)

add_executable(visual_integrator
  src/main.cpp
  src/app.cpp
  src/platform/window.cpp
  src/rendering/ray_scene.cpp src/rendering/ray_renderer.cpp
  src/rendering/renderer.cpp
  src/ui/menu.cpp 
  src/mathcore/parser.cpp
  src/visualization/voxel.cc  "include/visual_integrator/ui/lightMenu.h" "src/ui/lightMenu.cpp" "include/visual_integrator/ui/LightSettings.h" "include/visual_integrator/ui/SettingMenu.h" "src/ui/SettingMenu.cpp" "include/visual_integrator/mathcore/areaParser.h" "src/mathcore/areaParser.cpp" "include/visual_integrator/mathcore/meshBuilder.h" "src/mathcore/meshBuilder.cpp" "include/visual_integrator/mathcore/Points.h" "include/visual_integrator/rendering/meshbounds.h" "include/visual_integrator/mathcore/meshParameters.h" "include/visual_integrator/rendering/proj2DFrame.h")
set(shader_dir "${CMAKE_CURRENT_SOURCE_DIR}/src/rendering/shaders")
set(shader_output_dir "${CMAKE_CURRENT_BINARY_DIR}/shaders")
if(CMAKE_CONFIGURATION_TYPES)
  set(shader_output_dir "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/shaders")
endif()
file(GLOB shader_files CONFIGURE_DEPENDS "${shader_dir}/*.vert" "${shader_dir}/*.frag")
set(shader_outputs)
foreach(shader IN LISTS shader_files)
  get_filename_component(filename "${shader}" NAME)
  set(output "${shader_output_dir}/${filename}")
  add_custom_command(OUTPUT "${output}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${shader_output_dir}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${shader}" "${output}"
    DEPENDS "${shader}"
    VERBATIM)
  list(APPEND shader_outputs "${output}")
endforeach()
add_custom_target(copy_shaders DEPENDS ${shader_outputs})
add_dependencies(visual_integrator copy_shaders)
target_sources(visual_integrator PRIVATE src/rendering/shader_source.cpp)
target_include_directories(visual_integrator PRIVATE include)
target_link_libraries(visual_integrator PRIVATE
  muparser::muparser
  Eigen3::Eigen
  glad::glad
  glfw
  glm::glm
  imgui::imgui)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(visual_integrator PRIVATE -Wall -Wextra -Wpedantic)
elseif(MSVC)
  target_compile_options(visual_integrator PRIVATE /W4 /permissive-)
endif()

include(cmake/ClangFormat.cmake)

if(VISUAL_INTEGRATOR_BUILD_TESTS)
  enable_testing()
  add_test(NAME BuildTools.FormattingTargets
    COMMAND "${CMAKE_COMMAND}"
      "-DPROJECT_SOURCE=${PROJECT_SOURCE_DIR}"
      "-DTEST_DIRECTORY=${PROJECT_BINARY_DIR}/format-targets-test"
      "-DTEST_GENERATOR=${CMAKE_GENERATOR}"
      "-DCLANG_FORMAT_EXECUTABLE=${CLANG_FORMAT_EXECUTABLE}"
      -P "${PROJECT_SOURCE_DIR}/tests/format_targets_test.cmake")
  find_package(GTest CONFIG REQUIRED)
  add_executable(unit_tests tests/ray_test.cpp src/rendering/ray_scene.cpp tests/mesh_geometry_test.cpp tests/smoke_test.cpp "src/mathcore/parser.cpp"  "include/visual_integrator/ui/lightMenu.h" "src/ui/lightMenu.cpp" "include/visual_integrator/ui/LightSettings.h" "include/visual_integrator/ui/SettingMenu.h" "src/ui/SettingMenu.cpp" "include/visual_integrator/mathcore/areaParser.h" "src/mathcore/areaParser.cpp" "include/visual_integrator/mathcore/meshBuilder.h" "src/mathcore/meshBuilder.cpp" "include/visual_integrator/mathcore/Points.h" "include/visual_integrator/rendering/meshbounds.h" "include/visual_integrator/mathcore/meshParameters.h" "include/visual_integrator/rendering/proj2DFrame.h")
  target_include_directories(unit_tests PRIVATE include)
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(OpenGL QUIET COMPONENTS OpenGL EGL)
    if(TARGET OpenGL::EGL)
      target_sources(unit_tests PRIVATE tests/shadow_test.cpp src/rendering/ray_renderer.cpp src/rendering/renderer.cpp)
      target_link_options(unit_tests PRIVATE "LINKER:--wrap=glfwGetProcAddress")
      add_dependencies(unit_tests copy_shaders)
      target_link_libraries(unit_tests PRIVATE OpenGL::EGL OpenGL::OpenGL)
      target_compile_definitions(unit_tests PRIVATE SHADER_DIR="${PROJECT_SOURCE_DIR}/src/rendering/shaders/")
    endif()
  endif()
  target_link_libraries(unit_tests PRIVATE
    GTest::gtest_main
    muparser::muparser
    Eigen3::Eigen
    glad::glad
    glfw
    glm::glm
    imgui::imgui)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(unit_tests PRIVATE -Wall -Wextra -Wpedantic)
  elseif(MSVC)
    target_compile_options(unit_tests PRIVATE /W4 /permissive-)
  endif()
  include(GoogleTest)
  gtest_discover_tests(unit_tests)
endif()
