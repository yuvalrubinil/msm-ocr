cmake_minimum_required(VERSION 3.24)
project(mathocr CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Prebuilt libraries: opencv-mobile for the CV work, ncnn to run the CNN.
if(ANDROID)
  set(opencv_file opencv-mobile-4.14.0-android.zip)
  set(opencv_hash 2169b7cf49dcd8c314ea99efaa8106ce5de282ab01835cf34df08ed133cbbc9f)
  set(opencv_dir sdk/native/jni)
  set(ncnn_file ncnn-20261020-android.zip)
  set(ncnn_hash 62a9edb493ceb42a5c9cbf2d3a79b3f44bff06c625134ffb64d183dcc42c25fc)
  set(ncnn_dir ${ANDROID_ABI}/lib/cmake/ncnn)
elseif(IOS)
  if(CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
    set(opencv_file opencv-mobile-4.14.0-ios-simulator.zip)
    set(opencv_hash 4f0b9e2f2d8e90a290761df27075808f9432102accbe9fc00235c7edef9eaf9c)
    set(ncnn_file ncnn-20261020-ios-simulator.zip)
    set(ncnn_hash dd842be6f9b6688652c916be74e6e40ba431f3a009d1360d6ff34fdb8701d6e4)
  else()
    set(opencv_file opencv-mobile-4.14.0-ios.zip)
    set(opencv_hash 08946c9520f217b7a7b0066d20256ecea97ca09855669a179e9e5817c2b82567)
    set(ncnn_file ncnn-20261020-ios.zip)
    set(ncnn_hash a9f64778720a6932cd03ae224d5a8fab5ceb58294b692a1b8c9f97eaa05481be)
  endif()
else()  # desktop Linux
  set(opencv_file opencv-mobile-4.14.0-ubuntu-2604.zip)
  set(opencv_hash 537dc7b5638fb54153d13c4bb14a7fd2d79542a10796afffd17d93d45082e60c)
  set(opencv_dir lib/cmake/opencv4)
  set(ncnn_file ncnn-20261020-ubuntu-2604-shared.zip)
  set(ncnn_hash a774d2f4f75598f4849600c0a1e15f9e59b0460ce79cae905a90cabef7448c9e)
  set(ncnn_dir lib/cmake/ncnn)
endif()
include(FetchContent)
if(NOT OpenCV_DIR)
  FetchContent_Declare(opencv_mobile
    URL https://github.com/nihui/opencv-mobile/releases/download/v38/${opencv_file}
    URL_HASH SHA256=${opencv_hash}
    DOWNLOAD_EXTRACT_TIMESTAMP ON)
  FetchContent_MakeAvailable(opencv_mobile)
  set(OpenCV_DIR ${opencv_mobile_SOURCE_DIR}/${opencv_dir})
endif()
if(IOS)  # frameworks, which have no CMake files of their own
  # FetchContent takes away a zip's only folder, which here was opencv2.framework.
  set(frameworks ${CMAKE_CURRENT_BINARY_DIR}/frameworks)
  file(MAKE_DIRECTORY ${frameworks})
  file(CREATE_LINK ${opencv_mobile_SOURCE_DIR} ${frameworks}/opencv2.framework SYMBOLIC)
  add_library(opencv_core INTERFACE)
  target_compile_options(opencv_core INTERFACE -F${frameworks})
  target_link_options(opencv_core INTERFACE -F${frameworks} "SHELL:-framework opencv2")
  add_library(opencv_imgproc ALIAS opencv_core)
elseif(ANDROID)
  find_package(OpenCV REQUIRED core imgproc)
else()
  find_package(OpenCV REQUIRED core imgproc highgui)  # highgui: the tools open photos
endif()

if(NOT ncnn_DIR)
  FetchContent_Declare(ncnn_prebuilt
    URL https://github.com/Tencent/ncnn/releases/download/20261020/${ncnn_file}
    URL_HASH SHA256=${ncnn_hash}
    DOWNLOAD_EXTRACT_TIMESTAMP ON)
  FetchContent_MakeAvailable(ncnn_prebuilt)
  set(ncnn_DIR ${ncnn_prebuilt_SOURCE_DIR}/${ncnn_dir})
endif()
if(IOS)
  add_library(ncnn INTERFACE)
  target_include_directories(ncnn INTERFACE ${ncnn_prebuilt_SOURCE_DIR}/ncnn.framework/Headers/ncnn)
  target_link_options(ncnn INTERFACE -F${ncnn_prebuilt_SOURCE_DIR} "SHELL:-framework ncnn" "SHELL:-framework openmp")
else()
  find_package(ncnn REQUIRED)
endif()

# The pipeline's three components.
add_library(mathocr_cv STATIC cv/clean.cpp cv/find.cpp)
target_link_libraries(mathocr_cv PUBLIC opencv_core opencv_imgproc)
add_library(mathocr_cnn STATIC cnn/net.cpp cnn/repair.cpp cnn/recognize.cpp)
target_link_libraries(mathocr_cnn PUBLIC mathocr_cv PRIVATE ncnn)
add_library(mathocr_to_json STATIC to_json/group.cpp to_json/json.cpp)

# All of it.
add_library(mathocr STATIC pipeline.cpp)
target_link_libraries(mathocr PUBLIC mathocr_cv mathocr_cnn mathocr_to_json)
foreach(part mathocr_cv mathocr_cnn mathocr_to_json mathocr)
  target_include_directories(${part} PUBLIC include PRIVATE .)
  target_compile_options(${part} PRIVATE -Wall -Wextra)
endforeach()

if(ANDROID OR IOS)
  return()
endif()

# Desktop tools and tests.
add_executable(find_symbols tools/find_symbols.cpp)
target_link_libraries(find_symbols mathocr opencv_highgui)

add_executable(read_math tools/read_math.cpp)
target_link_libraries(read_math mathocr opencv_highgui)

add_executable(group_tokens tools/group_tokens.cpp)
target_include_directories(group_tokens PRIVATE .)
target_link_libraries(group_tokens mathocr)

enable_testing()
add_executable(test_symbols tests/test_symbols.cpp)
target_link_libraries(test_symbols mathocr)
add_test(NAME symbols COMMAND test_symbols)
add_executable(test_layout tests/test_layout.cpp)
target_include_directories(test_layout PRIVATE .)
target_link_libraries(test_layout mathocr)
add_test(NAME layout COMMAND test_layout)
add_executable(test_repair tests/test_repair.cpp)
target_include_directories(test_repair PRIVATE .)
target_link_libraries(test_repair mathocr)
add_test(NAME repair COMMAND test_repair)
