cmake_minimum_required(VERSION 3.16)
project(faust_orbit_ui_cpp LANGUAGES CXX)

option(FAUST_ORBIT_ENABLE_JUCE "Build JUCE component integration" OFF)
option(FAUST_ORBIT_BUILD_TESTS "Build tests" ON)

add_library(faust_orbit_ui_cpp
  faust_core_ui.cpp
  faust_ui_parse.cpp
  faust_orbit_ui.cpp
)

target_include_directories(faust_orbit_ui_cpp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(faust_orbit_ui_cpp PUBLIC cxx_std_17)

if (FAUST_ORBIT_ENABLE_JUCE)
  if (NOT TARGET juce::juce_gui_basics)
    find_package(juce CONFIG REQUIRED)
  endif()
  target_sources(faust_orbit_ui_cpp PRIVATE faust_orbit_juce_component.cpp)
  target_link_libraries(faust_orbit_ui_cpp PUBLIC juce::juce_gui_basics)
endif()

if (FAUST_ORBIT_BUILD_TESTS)
  enable_testing()
  add_executable(faust_orbit_ui_tests
    tests/test_main.cpp
  )
  target_link_libraries(faust_orbit_ui_tests PRIVATE faust_orbit_ui_cpp)
  add_test(NAME faust_orbit_ui_tests COMMAND faust_orbit_ui_tests)
endif()
