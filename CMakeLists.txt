cmake_minimum_required(VERSION 3.21) # $<TARGET_RUNTIME_DLLS>

project(
    "HandMouse"
    VERSION 0.1.0
    LANGUAGES CXX)

# Global CMake variables are set here
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Options
option(ENABLE_WARNINGS "Enable to add warnings to a target." ON)
option(ENABLE_WARNINGS_AS_ERRORS "Enable to treat warnings as errors." ON)
option(ENABLE_UNUSED_WARNINGS "Enable -Wunused warnings." OFF)

# Project/Library Names
set(EXECUTABLE_NAME "HandMouse")

# CMAKE MODULES
list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake/")
include(ConfigSafeGuards)

if(ENABLE_WARNINGS)
    include(Warnings)
endif()

# Prebuilt OpenCV / ONNX Runtime binaries use the MSVC ABI: cl or clang-cl only.
if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR
        "HandMouse needs an MSVC-ABI x64 compiler (clang-cl or cl). "
        "MinGW toolchains cannot link the prebuilt OpenCV / ONNX Runtime binaries.")
endif()

add_compile_definitions($<$<CONFIG:Debug>:DEBUG>)

# EXTERNAL LIBRARIES

# Set OpenCV_DIR (cache or environment variable) to the dir holding OpenCVConfig.cmake.
find_package(OpenCV CONFIG REQUIRED)

set(ONNXRUNTIME_ROOT "$ENV{ONNXRUNTIME_ROOT}" CACHE PATH
    "Extracted onnxruntime-win-x64 package (contains include/ and lib/)")
if(NOT EXISTS "${ONNXRUNTIME_ROOT}/include/onnxruntime_cxx_api.h")
    message(FATAL_ERROR
        "ONNX Runtime not found. Set ONNXRUNTIME_ROOT (env var or -DONNXRUNTIME_ROOT=...) "
        "to the extracted onnxruntime-win-x64 package. Current value: '${ONNXRUNTIME_ROOT}'")
endif()
find_library(ONNXRUNTIME_LIB onnxruntime
    PATHS "${ONNXRUNTIME_ROOT}/lib" NO_DEFAULT_PATH REQUIRED)
# The official zip ships the DLL in lib/; some layouts use bin/.
find_file(ONNXRUNTIME_DLL onnxruntime.dll
    PATHS "${ONNXRUNTIME_ROOT}/lib" "${ONNXRUNTIME_ROOT}/bin" NO_DEFAULT_PATH REQUIRED)

# Imported target => headers are SYSTEM, so they don't trip warnings-as-errors.
add_library(onnxruntime::onnxruntime SHARED IMPORTED)
set_target_properties(onnxruntime::onnxruntime PROPERTIES
    IMPORTED_IMPLIB "${ONNXRUNTIME_LIB}"
    IMPORTED_LOCATION "${ONNXRUNTIME_DLL}"
    INTERFACE_INCLUDE_DIRECTORIES "${ONNXRUNTIME_ROOT}/include")

# Executable
add_executable(${EXECUTABLE_NAME})
add_subdirectory(src)

target_compile_options(${EXECUTABLE_NAME} PRIVATE /utf-8)
target_compile_definitions(${EXECUTABLE_NAME} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

target_link_libraries(
    ${EXECUTABLE_NAME}
    PRIVATE
            ${OpenCV_LIBS}
            onnxruntime::onnxruntime
            user32)

if(${ENABLE_WARNINGS})
    target_set_warnings(
        TARGET
        ${EXECUTABLE_NAME}
        ENABLE
        ${ENABLE_WARNINGS}
        AS_ERRORS
        ${ENABLE_WARNINGS_AS_ERRORS})
endif()

# Copy OpenCV and ONNX Runtime DLLs next to the exe. Local onnxruntime.dll also
# wins over the older copy Windows ships in System32.
add_custom_command(
    TARGET ${EXECUTABLE_NAME}
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_RUNTIME_DLLS:${EXECUTABLE_NAME}>
            $<TARGET_FILE_DIR:${EXECUTABLE_NAME}>
    COMMAND_EXPAND_LISTS)
# ponytail: OpenCV videoio plugin DLLs (opencv_videoio_msmf*/ffmpeg*) are loaded at
# runtime, not linked, so they are not copied. Copy them once Camera is implemented.
