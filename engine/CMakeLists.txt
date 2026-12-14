cmake_minimum_required(VERSION 3.24)
if(CMAKE_HOST_APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "14.0" CACHE STRING "Minimum macOS version shared with the native host")
endif()
project(PlanetCompiler VERSION 0.6.0 LANGUAGES CXX)

include(CTest)

add_library(planet_core STATIC core/src/core.cpp core/src/history.cpp core/src/global.cpp core/src/catchment.cpp core/src/terrain.cpp core/src/terrain_view.cpp core/src/scale_globe.cpp core/src/scale_transition.cpp core/src/scale_morph.cpp core/src/scale_morph_upload.cpp
  core/src/scale_morph_color.cpp
  core/src/scale_morph_snapshot.cpp core/src/scale_morph_retirement.cpp core/src/scale_morph_upload_plan.cpp core/src/scale_morph_step.cpp core/src/scale_morph_requests.cpp core/src/scale_morph_start.cpp core/src/scale_morph_compact.cpp core/src/scale_morph_step_field.cpp core/src/scale_morph_continuity_field.cpp
  core/src/tectonics.cpp core/src/world_master.cpp core/src/detail_shape.cpp core/src/detail_fixture.cpp core/src/tile_stream.cpp core/src/erosion.cpp)
target_include_directories(planet_core SYSTEM PRIVATE third_party/boost-1.88.0/include)
set_source_files_properties(core/src/scale_morph.cpp PROPERTIES COMPILE_DEFINITIONS BOOST_MP_STANDALONE)
set_source_files_properties(core/src/terrain_view.cpp PROPERTIES COMPILE_OPTIONS
  "$<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-fno-fast-math;-ffp-contract=off>;$<$<CXX_COMPILER_ID:MSVC>:/fp:strict>")
add_library(planet::core ALIAS planet_core)
target_include_directories(planet_core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/core/include>)
target_compile_features(planet_core PUBLIC cxx_std_20)
find_package(Threads REQUIRED)
find_package(ZLIB REQUIRED)
target_link_libraries(planet_core PUBLIC Threads::Threads PRIVATE ZLIB::ZLIB)
target_compile_definitions(planet_core PRIVATE PLANET_CORE_VERSION="${PROJECT_VERSION}")
set_target_properties(planet_core PROPERTIES
  CXX_EXTENSIONS OFF
  POSITION_INDEPENDENT_CODE ON)

add_executable(planet-core core/tools/main.cpp)
target_link_libraries(planet-core PRIVATE planet::core)
set_target_properties(planet-core PROPERTIES CXX_EXTENSIONS OFF)

add_executable(planet-tectonics core/tools/tectonics_main.cpp)
target_link_libraries(planet-tectonics PRIVATE planet::core)
set_target_properties(planet-tectonics PROPERTIES CXX_EXTENSIONS OFF)

add_executable(planet-world core/tools/world_main.cpp)
target_link_libraries(planet-world PRIVATE planet::core)
set_target_properties(planet-world PROPERTIES CXX_EXTENSIONS OFF)

add_executable(planet-erode core/tools/erode_main.cpp)
target_link_libraries(planet-erode PRIVATE planet::core)
set_target_properties(planet-erode PROPERTIES CXX_EXTENSIONS OFF)
add_executable(planet-stream core/tools/stream_main.cpp)
target_link_libraries(planet-stream PRIVATE planet::core)
set_target_properties(planet-stream PROPERTIES CXX_EXTENSIONS OFF)

add_executable(planet-detail-fixture core/tools/detail_fixture_main.cpp)
target_link_libraries(planet-detail-fixture PRIVATE planet::core)
set_target_properties(planet-detail-fixture PROPERTIES CXX_EXTENSIONS OFF)

foreach(target IN ITEMS planet_core planet-core planet-tectonics planet-world planet-detail-fixture planet-stream planet-erode)
  target_compile_options(${target} PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>)
endforeach()

if(BUILD_TESTING)
  find_package(Threads REQUIRED)
  add_executable(planet-morph-start-tests tests/scale_morph_start_tests.cpp)
  add_executable(planet-morph-step-reference core/tools/scale_morph_step_reference.cpp)
  target_link_libraries(planet-morph-step-reference PRIVATE planet::core)
  add_executable(planet-morph-step-field-tests tests/scale_morph_step_field_tests.cpp)
  target_link_libraries(planet-morph-step-field-tests PRIVATE planet::core)
  add_test(NAME scale-morph-step-field-api COMMAND planet-morph-step-field-tests)
  add_executable(planet-morph-compact-tests tests/scale_morph_compact_tests.cpp)
  target_link_libraries(planet-morph-compact-tests PRIVATE planet::core)
  add_test(NAME scale-morph-compact-api COMMAND planet-morph-compact-tests)
  target_link_libraries(planet-morph-start-tests PRIVATE planet::core)
  add_test(NAME scale-morph-start-api COMMAND planet-morph-start-tests)
  add_executable(planet-morph-requests-tests tests/scale_morph_requests_tests.cpp)
  target_link_libraries(planet-morph-requests-tests PRIVATE planet::core)
  add_test(NAME scale-morph-requests-api COMMAND planet-morph-requests-tests)
  add_executable(planet-morph-step-tests tests/scale_morph_step_tests.cpp)
  target_link_libraries(planet-morph-step-tests PRIVATE planet::core)
  add_test(NAME scale-morph-step-api COMMAND planet-morph-step-tests)
  add_executable(planet-morph-frame-cost tests/scale_morph_frame_cost.cpp)
  target_link_libraries(planet-morph-frame-cost PRIVATE planet::core)
  add_executable(planet-morph-tests tests/scale_morph_tests.cpp)
  target_link_libraries(planet-morph-tests PRIVATE planet::core Threads::Threads)
  add_test(NAME scale-morph-api COMMAND planet-morph-tests)
  add_test(NAME scale-morph-upload-plan-api COMMAND planet-morph-tests --upload-plan-tests)
  add_test(NAME scale-morph-upload-api COMMAND planet-morph-tests --upload-tests)
  add_test(NAME scale-morph-retirement-api COMMAND planet-morph-tests --retirement-tests)
  add_test(NAME scale-morph-retarget-api COMMAND planet-morph-tests --retarget-tests)
  add_test(NAME scale-morph-color-plan-api COMMAND planet-morph-tests --color-plan-tests)
  add_test(NAME scale-morph-color-api COMMAND planet-morph-tests --color-tests)
  add_executable(planet-transition-tests tests/scale_transition_tests.cpp)
  target_link_libraries(planet-transition-tests PRIVATE planet::core)
  add_test(NAME scale-transition-api COMMAND planet-transition-tests)
  add_executable(planet-scale-tests tests/scale_globe_tests.cpp)
  target_link_libraries(planet-scale-tests PRIVATE planet::core)
  add_test(NAME scale-globe-api COMMAND planet-scale-tests)
  add_executable(planet-core-tests tests/core_tests.cpp)
  target_link_libraries(planet-core-tests PRIVATE planet::core)
  target_compile_definitions(planet-core-tests PRIVATE EXPECTED_CORE_VERSION="${PROJECT_VERSION}")
  set_target_properties(planet-core-tests PROPERTIES CXX_EXTENSIONS OFF)
  add_test(NAME core-api COMMAND planet-core-tests)
  add_executable(planet-history-tests tests/history_tests.cpp)
  target_link_libraries(planet-history-tests PRIVATE planet::core)
  set_target_properties(planet-history-tests PROPERTIES CXX_EXTENSIONS OFF)
  add_test(NAME history-api COMMAND planet-history-tests)
  add_executable(planet-tectonics-tests tests/tectonics_tests.cpp)
  target_link_libraries(planet-tectonics-tests PRIVATE planet::core)
  set_target_properties(planet-tectonics-tests PROPERTIES CXX_EXTENSIONS OFF)
  add_test(NAME tectonics-api COMMAND planet-tectonics-tests)
  add_executable(planet-world-tests tests/world_master_tests.cpp)
  target_link_libraries(planet-world-tests PRIVATE planet::core)
  set_target_properties(planet-world-tests PROPERTIES CXX_EXTENSIONS OFF)
  add_test(NAME world-master-api COMMAND planet-world-tests)
  add_executable(planet-stream-tests tests/tile_stream_tests.cpp)
  target_link_libraries(planet-stream-tests PRIVATE planet::core)
  set_target_properties(planet-stream-tests PROPERTIES CXX_EXTENSIONS OFF)
  add_test(NAME tile-stream-api COMMAND planet-stream-tests)
  add_executable(planet-erosion-tests tests/erosion_tests.cpp)
  target_link_libraries(planet-erosion-tests PRIVATE planet::core)
  set_target_properties(planet-erosion-tests PROPERTIES CXX_EXTENSIONS OFF)
  add_test(NAME erosion-api COMMAND planet-erosion-tests)
  # The C++ float mirror against the double reference on the shader fixture.
  add_test(NAME detail-fixture COMMAND planet-detail-fixture --out ${CMAKE_CURRENT_BINARY_DIR}/detail-fixture.bin)
  # The HLSL detail shader on a real shader stack (glslang -> SPIR-V -> Vulkan). Opt in with
  # -DPLANET_SHADER_CHECK_PYTHON=<python with numpy and wgpu>; needs glslangValidator.
  set(PLANET_SHADER_CHECK_PYTHON "" CACHE FILEPATH "Python with numpy and wgpu for the detail shader check")
  find_program(PLANET_GLSLANG glslangValidator)
  if(PLANET_SHADER_CHECK_PYTHON AND PLANET_GLSLANG)
    add_test(NAME detail-shader COMMAND ${PLANET_SHADER_CHECK_PYTHON} ${CMAKE_CURRENT_SOURCE_DIR}/scripts/check-detail-shader.py
             ${CMAKE_CURRENT_BINARY_DIR}/detail-fixture.bin)
    set_tests_properties(detail-shader PROPERTIES DEPENDS detail-fixture)
  endif()
  add_executable(planet-global-tests tests/global_tests.cpp)
  target_link_libraries(planet-global-tests PRIVATE planet::core)
  set_target_properties(planet-global-tests PROPERTIES CXX_EXTENSIONS OFF)
  add_test(NAME global-api COMMAND planet-global-tests)
  add_test(NAME global-cli COMMAND ${CMAKE_COMMAND}
    -DCLI=$<TARGET_FILE:planet-core>
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/global_cli_tests.cmake)
  add_executable(planet-catchment-tests tests/catchment_tests.cpp)
  target_link_libraries(planet-catchment-tests PRIVATE planet::core)
  set_target_properties(planet-catchment-tests PROPERTIES CXX_EXTENSIONS OFF)
  add_test(NAME catchment-api COMMAND planet-catchment-tests)
  add_test(NAME catchment-cli COMMAND ${CMAKE_COMMAND}
    -DCLI=$<TARGET_FILE:planet-core>
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/catchment_cli_tests.cmake)
  add_executable(planet-terrain-tests tests/terrain_tests.cpp)
  target_link_libraries(planet-terrain-tests PRIVATE planet::core)
  set_target_properties(planet-terrain-tests PROPERTIES CXX_EXTENSIONS OFF)
  add_test(NAME terrain-api COMMAND planet-terrain-tests)
  add_test(NAME terrain-cli COMMAND ${CMAKE_COMMAND}
    -DCLI=$<TARGET_FILE:planet-core>
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/terrain_cli_tests.cmake)
  add_executable(planet-terrain-view-tests tests/terrain_view_tests.cpp)
  target_link_libraries(planet-terrain-view-tests PRIVATE planet::core)
  set_target_properties(planet-terrain-view-tests PROPERTIES CXX_EXTENSIONS OFF)
  add_test(NAME terrain-view-api COMMAND planet-terrain-view-tests)
  add_test(NAME terrain-view-cli COMMAND ${CMAKE_COMMAND}
    -DCLI=$<TARGET_FILE:planet-core>
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/terrain_view_cli_tests.cmake)
  add_test(NAME core-cli COMMAND ${CMAKE_COMMAND}
    -DCLI=$<TARGET_FILE:planet-core>
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_tests.cmake)
endif()
