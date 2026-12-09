cmake_minimum_required(VERSION 3.25)

project(
    "cam-cursor"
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
option(ENABLE_DEV_MODE "Camera preview and perf measurements. Always on in Debug." OFF)

# Project/Library Names
set(EXECUTABLE_NAME "cam-cursor")

# CMAKE MODULES
list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake/")
include(ConfigSafeGuards)

if(ENABLE_WARNINGS)
    include(Warnings)
endif()

# Prebuilt OpenCV binaries use the MSVC ABI: cl or clang-cl only.
if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR
        "cam-cursor needs an MSVC-ABI x64 compiler (clang-cl or cl). "
        "MinGW toolchains cannot link the prebuilt OpenCV binaries.")
endif()

add_compile_definitions($<$<CONFIG:Debug>:DEBUG>)
add_compile_definitions($<$<OR:$<CONFIG:Debug>,$<BOOL:${ENABLE_DEV_MODE}>>:CAM_CURSOR_DEV_MODE>)

# EXTERNAL LIBRARIES

# Set OpenCV_DIR (cache or environment variable) to the dir holding OpenCVConfig.cmake.
find_package(OpenCV CONFIG REQUIRED)
include(FetchContent)
FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG v1.17.0
    GIT_SHALLOW TRUE
    SYSTEM
)
Fetchcontent_MakeAvailable(spdlog)

# Executable
add_executable(${EXECUTABLE_NAME})
add_subdirectory(src)

target_compile_options(${EXECUTABLE_NAME} PRIVATE /utf-8)
target_compile_definitions(${EXECUTABLE_NAME} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX
                           MODEL_DIR="${PROJECT_SOURCE_DIR}/models")

target_link_libraries(
    ${EXECUTABLE_NAME}
    PRIVATE
            ${OpenCV_LIBS}
            spdlog::spdlog
            user32
            shell32)

if(${ENABLE_WARNINGS})
    target_set_warnings(
        TARGET
        ${EXECUTABLE_NAME}
        ENABLE
        ${ENABLE_WARNINGS}
        AS_ERRORS
        ${ENABLE_WARNINGS_AS_ERRORS})
endif()

# Copy OpenCV DLLs next to the exe.
add_custom_command(
    TARGET ${EXECUTABLE_NAME}
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_RUNTIME_DLLS:${EXECUTABLE_NAME}>
            $<TARGET_FILE_DIR:${EXECUTABLE_NAME}>
    COMMAND_EXPAND_LISTS)
# ponytail: OpenCV videoio plugin DLLs (opencv_videoio_msmf*/ffmpeg*) are loaded at
# runtime, not linked, so they are not copied. Copy them once Camera is implemented.
