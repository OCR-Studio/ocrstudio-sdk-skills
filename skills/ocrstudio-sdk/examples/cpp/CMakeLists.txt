cmake_minimum_required(VERSION 3.12)
project(ocrstudio_smoke_test CXX)
set(CMAKE_CXX_STANDARD 11)

set(OCRSTUDIO_SDK_DIR "" CACHE PATH "Path to OCRStudioSDK-<Platform> (Ubuntu, Windows, MacOS)")
if(NOT EXISTS "${OCRSTUDIO_SDK_DIR}/include/ocrstudiosdk/ocr_studio_instance.h")
  message(FATAL_ERROR "Set -DOCRSTUDIO_SDK_DIR=<path to OCRStudioSDK-<Platform>>")
endif()

add_library(ocrstudiosdk SHARED IMPORTED)
if(WIN32)
  set_target_properties(ocrstudiosdk PROPERTIES
    IMPORTED_LOCATION "${OCRSTUDIO_SDK_DIR}/bin/ocrstudiosdk.dll"
    IMPORTED_IMPLIB   "${OCRSTUDIO_SDK_DIR}/lib/ocrstudiosdk.lib")
elseif(APPLE)
  set_target_properties(ocrstudiosdk PROPERTIES IMPORTED_LOCATION "${OCRSTUDIO_SDK_DIR}/bin/libocrstudiosdk.dylib")
else()
  set_target_properties(ocrstudiosdk PROPERTIES IMPORTED_LOCATION "${OCRSTUDIO_SDK_DIR}/bin/libocrstudiosdk.so")
endif()
target_include_directories(ocrstudiosdk INTERFACE "${OCRSTUDIO_SDK_DIR}/include")

add_executable(smoke_test smoke_test.cpp)
target_link_libraries(smoke_test PRIVATE ocrstudiosdk)
set_target_properties(smoke_test PROPERTIES BUILD_RPATH "${OCRSTUDIO_SDK_DIR}/bin")

if(WIN32)
  add_custom_command(TARGET smoke_test POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${OCRSTUDIO_SDK_DIR}/bin/ocrstudiosdk.dll" $<TARGET_FILE_DIR:smoke_test>)
endif()
