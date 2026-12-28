#pragma once
#include <opencv2/opencv.hpp>
#include "HandTracker.hpp"
#include "HandCursorController.hpp"
#include "TrayIcon.hpp"

namespace camcursor
{
class App
{
public:
    explicit App(cv::VideoCapture&& capture);
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    // main loop, returns when the user closes the app
    void run();

private:
    // order matters: the controller is initialized with the tracker's frame size
    HandTracker          m_hand_tracker;
    HandCursorController m_cursor_controller;
    TrayIcon             m_tray;

    static constexpr const char* DEV_WINDOW_NAME = "Live cam";

    static constexpr int ESC_KEY    = 27;
    static constexpr int L_KEY_CODE = 0x4C;
};
} // namespace camcursor
