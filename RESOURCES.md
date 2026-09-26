# Resources

Curated references for building HandMouse. Items marked **★** are the essential ones — read those first; the rest are for when you hit that part of the project.

Versions this repo is tested with: OpenCV 5.0.0, ONNX Runtime 1.30.0, clang-cl 21, CMake 4.0. OpenCV links below point at the `4.x` docs where the API is unchanged; the [5.x docs](https://docs.opencv.org/5.x/) mirror the same structure.

## Contents

1. [How the pieces fit](#1-how-the-pieces-fit)
2. [Hand-tracking models](#2-hand-tracking-models)
3. [ONNX Runtime](#3-onnx-runtime)
4. [OpenCV](#4-opencv)
5. [Smoothing and gestures](#5-smoothing-and-gestures)
6. [Windows mouse input](#6-windows-mouse-input)
7. [C++](#7-c)
8. [CMake and toolchain](#8-cmake-and-toolchain)
9. [Tools, debugging, testing](#9-tools-debugging-testing)

---

## 1. How the pieces fit

MediaPipe-style hand tracking is a **two-stage** pipeline. A single "hand landmark" model is not enough on its own — it expects a cropped, rotated image of one hand.

```
webcam frame ──► palm detector ──► rotated hand crop ──► landmark model ──► 21 keypoints
  (Camera)       (HandLandmarker)   (warpAffine)          (HandLandmarker)    (HandLandmarks)
                                                                                  │
      cursor  ◄── WindowsInput ◄── CursorController ◄── HandSmoother ◄── GestureDetector
```

Once a hand is found, the next frame's crop can be derived from the previous landmarks, so the palm detector only needs to rerun when tracking is lost.

| Module | Main resources |
|---|---|
| `camera/` | [§4 OpenCV video capture](#video-capture) |
| `inference/` | [§2 models](#2-hand-tracking-models), [§3 ONNX Runtime](#3-onnx-runtime), [§4 image transforms](#image-processing) |
| `hand/` | [§2 landmark layout](#understand-the-pipeline), [§5 smoothing and gestures](#5-smoothing-and-gestures) |
| `cursor/`, `platform/windows/` | [§6 Windows mouse input](#6-windows-mouse-input) |
| `visualization/` | [§4 drawing and windows](#drawing-and-display) |

---

## 2. Hand-tracking models

### Get ONNX models

- **★ [OpenCV Zoo — palm_detection_mediapipe](https://github.com/opencv/opencv_zoo/tree/main/models/palm_detection_mediapipe)** — MediaPipe palm detector already converted to ONNX (fp32 + int8). Includes **`demo.cpp`** (C++ pre/post-processing, anchor decoding, NMS) and `mp_palmdet.py`.
- **★ [OpenCV Zoo — handpose_estimation_mediapipe](https://github.com/opencv/opencv_zoo/tree/main/models/handpose_estimation_mediapipe)** — matching 21-keypoint landmark model in ONNX (Apache-2.0). `mp_handpose.py` shows exactly how to crop/rotate the input and map outputs back to the frame — port that to C++.
  - Model files are stored with Git LFS: download via the GitHub "Download raw file" button or `git lfs pull`, not by saving the page.
- [PINTO model zoo — 033 Hand Detection and Tracking](https://github.com/PINTO0309/PINTO_model_zoo/tree/main/033_Hand_Detection_and_Tracking) — alternative conversions of many MediaPipe hand model versions (`download.sh`).
- [tf2onnx](https://github.com/onnx/tensorflow-onnx) — converts TFLite → ONNX yourself if you want a newer MediaPipe model than the zoos offer.

### Understand the pipeline

- **★ [MediaPipe Hand Landmarker guide](https://ai.google.dev/edge/mediapipe/solutions/vision/hand_landmarker)** — landmark index diagram (0 = wrist, 4 = thumb tip, 8 = index tip, …), handedness, world vs. image coordinates.
- **★ [MediaPipe Hands paper (arXiv 2006.10214)](https://arxiv.org/abs/2006.10214)** — short read; explains palm detection, crop rotation, and landmark regression.
- [BlazeFace paper (arXiv 1907.05047)](https://arxiv.org/abs/1907.05047) — the SSD-style anchor scheme the palm detector reuses; read when decoding detector output.
- MediaPipe source graphs (ground truth for constants — anchor config, ROI scale/shift, rotation):
  - [modules/palm_detection](https://github.com/google-ai-edge/mediapipe/tree/master/mediapipe/modules/palm_detection)
  - [modules/hand_landmark](https://github.com/google-ai-edge/mediapipe/tree/master/mediapipe/modules/hand_landmark)

---

## 3. ONNX Runtime

- **★ [Get started with C++](https://onnxruntime.ai/docs/get-started/with-cpp.html)** — `Ort::Env`, `Ort::Session`, `Ort::Value`, running a session.
- **★ [C/C++ API reference](https://onnxruntime.ai/docs/api/c/)** — look up `Ort::Session::Run`, `GetInputTypeInfo`, `Ort::MemoryInfo::CreateCpu`, `Ort::Value::CreateTensor`.
- **★ [onnxruntime-inference-examples / c_cxx](https://github.com/microsoft/onnxruntime-inference-examples/tree/main/c_cxx)** — complete C++ samples, including image models.
- [Threading](https://onnxruntime.ai/docs/performance/tune-performance/threading.html) — `SetIntraOpNumThreads`; relevant because the webcam loop competes for CPU.
- [Graph optimizations](https://onnxruntime.ai/docs/performance/model-optimizations/graph-optimizations.html) — `SetGraphOptimizationLevel`, saving the optimized model.
- [ONNX Runtime docs home](https://onnxruntime.ai/docs/)
- [ONNX operator/IR reference](https://onnx.ai/onnx/) — when a model's inputs/outputs or ops are unclear.

Watch for: tensor layout (NHWC vs NCHW — check with Netron, §9), input normalization (`[0,1]` vs `[-1,1]`), and on Windows, `ORTCHAR_T` is `wchar_t`, so model paths are `std::wstring` / `L"..."`.

---

## 4. OpenCV

### Basics

- **★ [Mat — the basic image container](https://docs.opencv.org/4.x/d6/d6d/tutorial_mat_the_basic_image_container.html)** — ownership, reference counting, `clone()`, continuous memory (matters when handing pixels to ONNX Runtime).
- [Installation on Windows](https://docs.opencv.org/4.x/d3/d52/tutorial_windows_install.html)

### Video capture

- **★ [cv::VideoCapture](https://docs.opencv.org/4.x/d8/dfe/classcv_1_1VideoCapture.html)** — open camera, `set(CAP_PROP_FRAME_WIDTH/HEIGHT/FPS)`, `read()`.
- **★ [Video I/O overview](https://docs.opencv.org/4.x/d0/da7/videoio_overview.html)** — backends (`CAP_MSMF`, `CAP_DSHOW`) and plugins. OpenCV 5 prebuilt loads MSMF from `opencv_videoio_msmf*.dll` at runtime — see note in `CMakeLists.txt`.

### Image processing

- **★ [Geometric transforms](https://docs.opencv.org/4.x/da/d54/group__imgproc__transform.html)** — `resize`, `getRotationMatrix2D`, `warpAffine`, `invertAffineTransform`: the rotated hand crop and mapping landmarks back to the frame.
- [cv::dnn](https://docs.opencv.org/4.x/d6/d0f/group__dnn.html) — only for `blobFromImage` (resize + normalize + HWC→CHW in one call) and `NMSBoxes`. Inference itself stays in ONNX Runtime.

### Drawing and display

- [Drawing functions](https://docs.opencv.org/4.x/d6/d6e/group__imgproc__draw.html) — `circle`, `line`, `putText` for `HandVisualizer`.
- [HighGUI](https://docs.opencv.org/4.x/d7/dfc/group__highgui.html) — `imshow`, `waitKey`, window handling.

---

## 5. Smoothing and gestures

- **★ [1€ Filter](https://gery.casiez.net/1euro/)** — the standard filter for jittery pointer input; low lag during fast motion, stable when still. Page has the paper, an interactive demo, and a C++ reference implementation. MediaPipe itself uses it for landmarks. Good fit for `HandSmoother`.
- [MediaPipe Gesture Recognizer](https://ai.google.dev/edge/mediapipe/solutions/vision/gesture_recognizer) — list of canned gestures; useful for inspiration, but rule-based logic on landmarks is simpler here: e.g. pinch = distance(thumb tip 4, index tip 8) divided by a hand-size reference such as distance(wrist 0, middle MCP 9), with separate press/release thresholds (hysteresis) so clicks don't flicker.

---

## 6. Windows mouse input

- **★ [SendInput](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-sendinput)** — clicks, drags, scroll. Read the Remarks on UIPI: input to elevated (admin) windows is silently blocked.
- **★ [MOUSEINPUT](https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-mouseinput)** — `MOUSEEVENTF_ABSOLUTE` uses a 0–65535 coordinate space; add `MOUSEEVENTF_VIRTUALDESK` for multi-monitor.
- [SetCursorPos](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setcursorpos) — simplest way to move the cursor.
- **★ [High-DPI desktop apps](https://learn.microsoft.com/en-us/windows/win32/hidpi/high-dpi-desktop-application-development-on-windows)** + [SetProcessDpiAwarenessContext](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setprocessdpiawarenesscontext) — **this machine already shows it**: the scaffold reports `1536x864`, a 1920×1080 screen at 125 % scaling. Without per-monitor DPI awareness, cursor math is done in scaled coordinates.
- [GetSystemMetrics](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getsystemmetrics) — `SM_CXSCREEN` (primary) vs `SM_CXVIRTUALSCREEN` (all monitors).
- [Multiple display monitors](https://learn.microsoft.com/en-us/windows/win32/gdi/multiple-display-monitors)
- [RegisterHotKey](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerhotkey) — a global hotkey to toggle tracking off when the hand-controlled cursor misbehaves.
- [Learn to program for Windows](https://learn.microsoft.com/en-us/windows/win32/learnwin32/learn-to-program-for-windows) — Win32 fundamentals, if unfamiliar.

---

## 7. C++

- **★ [cppreference](https://en.cppreference.com/w/)** — language and standard library reference (`<chrono>` for frame timing, `<span>`, `<array>`, `std::optional` for "no hand this frame").
- [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines) — ownership, RAII, interfaces.
- [learncpp.com](https://www.learncpp.com/) — structured tutorial for filling gaps.

---

## 8. CMake and toolchain

- **★ [An Introduction to Modern CMake](https://cliutils.gitlab.io/modern-cmake/)** — target-based CMake, the style this repo uses.
- [CMake tutorial](https://cmake.org/cmake/help/latest/guide/tutorial/index.html) — official step-by-step.
- [cmake-presets](https://cmake.org/cmake/help/latest/manual/cmake-presets.7.html) — `CMakePresets.json` / `CMakeUserPresets.json`.
- [Generator expressions](https://cmake.org/cmake/help/latest/manual/cmake-generator-expressions.7.html) — `$<TARGET_RUNTIME_DLLS>` and friends used for DLL copying.
- [Clang user manual — clang-cl section](https://clang.llvm.org/docs/UsersManual.html#clang-cl) — which MSVC flags clang-cl accepts.
- [Clang/LLVM in Visual Studio CMake projects](https://learn.microsoft.com/en-us/cpp/build/clang-support-cmake)
- [CMake projects in Visual Studio](https://learn.microsoft.com/en-us/cpp/build/cmake-projects-in-visual-studio)
- [VS Code CMake Tools](https://github.com/microsoft/vscode-cmake-tools) — preset support, debugging config.

---

## 9. Tools, debugging, testing

- **★ [Netron](https://netron.app/)** — open any `.onnx` in the browser to see input/output names, shapes, and layout. Do this before writing any inference code.
- [Visual Studio profiling](https://learn.microsoft.com/en-us/visualstudio/profiling/) — CPU usage per function; find whether capture, inference, or drawing eats the frame budget.
- [Tracy](https://github.com/wolfpld/tracy) — frame profiler for real-time loops; optional, if the VS profiler isn't enough.
- [doctest](https://github.com/doctest/doctest) — single-header test framework; drop in a header when `tests/` gets its first test (gesture thresholds and coordinate mapping are the pure logic worth testing).
- [CTest](https://cmake.org/cmake/help/latest/manual/ctest.1.html) — run tests with `ctest` once a test target exists.
