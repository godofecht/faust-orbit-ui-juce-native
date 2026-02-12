cmake_minimum_required(VERSION 3.22)
project(faust_orbit_ui VERSION 0.1.0 LANGUAGES C CXX)

option(FAUST_ORBIT_BUILD_CPP_CORE "Build C++ orbit core library/tests" ON)
option(FAUST_ORBIT_BUILD_JUCE_PLUGIN "Build JUCE webview plugin" ON)

if (FAUST_ORBIT_BUILD_CPP_CORE)
  add_subdirectory(cpp)
endif()

if (FAUST_ORBIT_BUILD_JUCE_PLUGIN)
  add_subdirectory(juce-plugin)
endif()
