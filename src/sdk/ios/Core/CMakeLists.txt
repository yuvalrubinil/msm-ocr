cmake_minimum_required(VERSION 3.24)
project(mathocr_core CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)  # so that it doesn't clash with an app's own OpenCV or ncnn
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
add_subdirectory(../../../vision_pipeline vision_pipeline EXCLUDE_FROM_ALL)
add_subdirectory(../../shared shared)

# The CNN, as C++.
set(model ${CMAKE_CURRENT_SOURCE_DIR}/../../../../assets/model)
set(code "#include <cstdint>\n")
foreach(part Param:symbols.param:char Bin:symbols.bin:uint8_t)
  string(REPLACE ":" ";" part ${part})
  list(GET part 0 name)
  list(GET part 1 file)
  list(GET part 2 type)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${model}/${file})
  file(READ ${model}/${file} hex HEX)
  string(REGEX REPLACE "(..)" "0x\\1," hex "${hex}")
  string(APPEND code "alignas(16) static const ${type} kModel${name}[] = {${hex}};\n")
endforeach()
file(GENERATE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/model/model.h CONTENT "${code}")

add_library(MathOcrCore SHARED mathocr_core.cpp mathocr_core.h)
target_include_directories(MathOcrCore PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/model)
target_link_libraries(MathOcrCore PRIVATE mathocr mathocr_shared)
if(APPLE)
  target_sources(MathOcrCore PRIVATE module.modulemap)
  set_source_files_properties(module.modulemap PROPERTIES MACOSX_PACKAGE_LOCATION Modules)
  set_target_properties(MathOcrCore PROPERTIES
    FRAMEWORK TRUE
    PUBLIC_HEADER mathocr_core.h
    MACOSX_FRAMEWORK_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/Info.plist
    XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED NO)
  target_link_options(MathOcrCore PRIVATE
    -Wl,-dead_strip -Wl,-x "-Wl,-exported_symbol,_mathocr_*")
else()
  target_link_options(MathOcrCore PRIVATE -Wl,--exclude-libs,ALL -Wl,--no-undefined)
endif()
