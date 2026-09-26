# add new code files here to compile
target_sources(
    ${EXECUTABLE_NAME}
    PRIVATE
    main.cpp

    camera/Camera.h
    camera/Camera.cpp

    inference/HandLandmarker.h
    inference/HandLandmarker.cpp

    hand/HandLandmarks.h
    hand/GestureDetector.h
    hand/GestureDetector.cpp
    hand/HandSmoother.h
    hand/HandSmoother.cpp

    cursor/CursorController.h
    cursor/CursorController.cpp

    platform/windows/WindowsInput.h
    platform/windows/WindowsInput.cpp

    visualization/HandVisualizer.h
    visualization/HandVisualizer.cpp
)

target_include_directories(
    ${EXECUTABLE_NAME}
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)
