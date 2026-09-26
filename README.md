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
      "name": "local",
      "inherits": "clang-cl",
      "cacheVariables": {
        "OpenCV_DIR": "C:/libs/opencv/build",
        "ONNXRUNTIME_ROOT": "C:/libs/onnxruntime-win-x64-1.30.0"
      }
    }
  ],
  "buildPresets": [
    { "name": "local-debug", "configurePreset": "local", "configuration": "Debug" },
    { "name": "local-release", "configurePreset": "local", "configuration": "Release" }
  ]
}
```

## Build

From **Developer PowerShell for VS 2022**. This sets up the SDK and STL paths that clang-cl needs.

```powershell
cmake --preset clang-cl
cmake --build --preset debug      # -> build\Debug\HandMouse.exe
cmake --build --preset release    # -> build\Release\HandMouse.exe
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
