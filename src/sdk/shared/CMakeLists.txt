cmake_minimum_required(VERSION 3.24)
project(mathocr_shared CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# What the scanner does, the same on Android and iOS.
add_library(mathocr_shared STATIC focus.cpp editor.cpp)
target_include_directories(mathocr_shared PUBLIC . ../../vision_pipeline/include)
target_compile_options(mathocr_shared PRIVATE -Wall -Wextra)

if(PROJECT_IS_TOP_LEVEL)
  add_executable(test_shared test_shared.cpp)
  target_link_libraries(test_shared mathocr_shared)
endif()
