# add new code files here to compile
target_sources(
    ${EXECUTABLE_NAME}
    PRIVATE
    main.cpp
    app/App.cpp
    engine/CursorController.cpp
    engine/HandTracker.cpp
    engine/TrayIcon.cpp
    engine/HiddenWindow.cpp
    inference/HandPoseEstimator.cpp
    inference/OutputTranslation.cpp
    inference/PalmDetector.cpp
    utils/Utility.cpp
    utils/Visualization.cpp
)

target_include_directories(
    ${EXECUTABLE_NAME}
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)
