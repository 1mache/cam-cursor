cmake_minimum_required(VERSION 3.21) # $<TARGET_RUNTIME_DLLS>
project(HandMouse LANGUAGES CXX)

# Prebuilt OpenCV / ONNX Runtime binaries use the MSVC ABI: cl or clang-cl only.
if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR
        "HandMouse needs an MSVC-ABI x64 compiler (clang-cl or cl). "
        "MinGW toolchains cannot link the prebuilt OpenCV / ONNX Runtime binaries.")
endif()

# --- Dependencies ------------------------------------------------------------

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

add_library(onnxruntime::onnxruntime SHARED IMPORTED)
set_target_properties(onnxruntime::onnxruntime PROPERTIES
    IMPORTED_IMPLIB "${ONNXRUNTIME_LIB}"
    IMPORTED_LOCATION "${ONNXRUNTIME_DLL}"
    INTERFACE_INCLUDE_DIRECTORIES "${ONNXRUNTIME_ROOT}/include")

# --- Executable --------------------------------------------------------------

add_executable(HandMouse
    src/main.cpp
    src/camera/Camera.cpp
    src/inference/HandLandmarker.cpp
    src/hand/GestureDetector.cpp
    src/hand/HandSmoother.cpp
    src/cursor/CursorController.cpp
    src/platform/windows/WindowsInput.cpp
    src/visualization/HandVisualizer.cpp
)

target_compile_features(HandMouse PRIVATE cxx_std_20)
set_target_properties(HandMouse PROPERTIES CXX_EXTENSIONS OFF)
target_compile_options(HandMouse PRIVATE /W4 /permissive- /utf-8)
target_compile_definitions(HandMouse PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_include_directories(HandMouse PRIVATE src)

target_link_libraries(HandMouse PRIVATE
    ${OpenCV_LIBS}
    onnxruntime::onnxruntime
    user32
)

# Copy OpenCV and ONNX Runtime DLLs next to the exe. Local onnxruntime.dll also
# wins over the older copy Windows ships in System32.
add_custom_command(TARGET HandMouse POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_RUNTIME_DLLS:HandMouse> $<TARGET_FILE_DIR:HandMouse>
    COMMAND_EXPAND_LISTS)
# ponytail: OpenCV videoio plugin DLLs (opencv_videoio_msmf*/ffmpeg*) are loaded at
# runtime, not linked, so they are not copied. Copy them once Camera is implemented.
