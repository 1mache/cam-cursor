# add new code files here to compile
target_sources(
    ${EXECUTABLE_NAME}
    PRIVATE
    main.cpp
    App.cpp
    PalmDetector.cpp
    HandPoseEstimator.cpp
    OutputTranslation.cpp
    HandCursorController.cpp
    Visualization.cpp
    HandTracker.cpp
    TrayIcon.cpp
    Utility.cpp
)

target_include_directories(
    ${EXECUTABLE_NAME}
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)
