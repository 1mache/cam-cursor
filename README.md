# HandMouse

Native Windows C++20 app (planned): webcam capture with OpenCV → hand landmarks via ONNX Runtime → gesture detection → mouse cursor control through Win32.

**Current state: scaffold only.** `main.cpp` prints the OpenCV and ONNX Runtime versions and the screen size to prove the dependencies compile, link and load. All other classes are empty stubs.

See [RESOURCES.md](RESOURCES.md) for docs, models and tutorials.

## Prerequisites

- Windows 10/11 x64
- Visual Studio 2022 with the "Desktop development with C++" workload (provides the Windows SDK and MSVC STL)
- LLVM with `clang-cl` on `PATH` (tested with 21.x). `cl.exe` also works.
- Ninja and CMake ≥ 3.21

The prebuilt OpenCV and ONNX Runtime binaries use the MSVC ABI. Use `clang-cl` or `cl`. MinGW toolchains (including MSYS2 clang/gcc) can't link them, so CMake stops with an error if you try.

## Dependencies

| Dependency | Get | Point CMake at it |
|---|---|---|
| OpenCV 4.x or 5.x (tested 5.0.0) | Windows release from <https://opencv.org/releases/> (self-extracting archive) | `OpenCV_DIR=<opencv>\build` (the folder with `OpenCVConfig.cmake`) |
| ONNX Runtime CPU (tested 1.30.0) | `onnxruntime-win-x64-<version>.zip` from <https://github.com/microsoft/onnxruntime/releases> | `ONNXRUNTIME_ROOT=<extracted folder>` (contains `include\` and `lib\`) |

You can set both as environment variables, pass them as `-D` options at configure time, or put them in a `CMakeUserPresets.json` file (git-ignored):

```json
{
  "version": 3,
  "configurePresets": [
    {
      "name": "local-debug",
      "inherits": "x64-debug",
      "cacheVariables": {
        "OpenCV_DIR": "C:/libs/opencv/build",
        "ONNXRUNTIME_ROOT": "C:/libs/onnxruntime-win-x64-1.30.0"
      }
    }
  ]
}
```

## Build

From **Developer PowerShell for VS 2022**. This sets up the SDK and STL paths that clang-cl needs.

```powershell
cmake --preset x64-debug
cmake --build --preset default-build-windows   # -> build-x64-debug\HandMouse.exe
cmake --preset x64-release
cmake --build --preset release-build-windows   # -> build-x64-release\HandMouse.exe
```

Warnings are errors in Debug (`ENABLE_WARNINGS_AS_ERRORS`, see `cmake/Warnings.cmake`); Release builds skip the extra warnings.

## Lint / format

`compile_commands.json` lands in the build dir, so run clang-tidy after configuring.

```powershell
python tools/run-clang-format.py -r src          # diff; add -i to apply
python tools/run-clang-tidy.py -p build-x64-debug src
python tools/run-cppcheck.py src
```

After each build, the OpenCV and ONNX Runtime DLLs are copied next to the executable.

Visual Studio ("Open Folder") and VS Code (CMake Tools extension) both detect the preset and load the x64 developer environment automatically.

## Layout

```
src/
  main.cpp
  camera/           Camera            webcam capture (OpenCV)
  inference/        HandLandmarker    ONNX Runtime model wrapper
  hand/             HandLandmarks, GestureDetector, HandSmoother
  cursor/           CursorController  hand position -> screen position
  platform/windows/ WindowsInput      SetCursorPos / SendInput
  visualization/    HandVisualizer    debug overlay
models/             ONNX model files (not committed yet)
tests/              (empty)
```
