#include <opencv2/opencv.hpp>
#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>
#include <opencv2/highgui.hpp>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <windows.h>

#include <filesystem>
#include <numeric>

#include "HandPoseEstimator.hpp"
#include "HandCursorController.hpp"
#include "PalmDetector.hpp"
#include "RAIIClock.hpp"
#include "Utility.hpp"
#include "Visualization.hpp"
#include "HandTracker.hpp"
#include "TrayIcon.hpp"

namespace camcursor
{

// default camera
static constexpr int DEVICE_ID      = 0;
static constexpr int API_ID         = cv::CAP_ANY;
static constexpr int ESC_KEY        = 27;
static constexpr int L_KEY_CODE     = 0x4C;
static constexpr int LOCK_HOTKEY_ID = 1;

// MODEL_DIR is set by CMake to <repo>/models, so the exe finds the models
// no matter which directory it is started from.
static const std::string PALM_MODEL_PATH = MODEL_DIR "/palm_detection_mediapipe_2023feb.onnx";
static const std::string HAND_MODEL_PATH = MODEL_DIR "/handpose_estimation_mediapipe_2023feb.onnx";

void loggerInit()
{
    auto log_console = std::make_shared<spdlog::sinks::stderr_color_sink_mt>();
    auto log_file    = std::make_shared<spdlog::sinks::basic_file_sink_mt>("logs/cam-cursor.log", true);

    auto logger = std::make_shared<spdlog::logger>("cam-cursor", spdlog::sinks_init_list{log_console, log_file});
    spdlog::set_default_logger(logger);
    spdlog::flush_on(spdlog::level::warn);
    spdlog::set_pattern("[%H:%M:%S.%e] [%^%l%$] %v");

    #ifdef DEBUG
    // by default its info
        spdlog::set_level(spdlog::level::debug);
    #endif
}

bool checkUserLocked(bool locked)
{
    // what is it before we change
    bool was_locked = locked;

    // check messages
    MSG msg;
    if(auto have_msg = PeekMessageW(&msg, nullptr, 0,0, PM_REMOVE))
    {
        if(msg.message == WM_HOTKEY && msg.wParam == LOCK_HOTKEY_ID)
        {
            spdlog::info("Hotkey press detected");
            locked = !locked;
        }
    }

    if(!was_locked && locked)
    {
        spdlog::info("Controls locked");
    }
    if(was_locked && !locked)
    {
        spdlog::info("Controls unlocked");
    }

    return locked;
}
} // namespace camcursor

int main()
{
    using namespace camcursor;

    loggerInit();

    // to get cursor position in raw pixels
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); // Win10 1703+

    // readNet throws on a missing file; check first for a readable message
    assertFatal(std::filesystem::exists(PALM_MODEL_PATH), "Palm model not found: " + PALM_MODEL_PATH);
    assertFatal(std::filesystem::exists(HAND_MODEL_PATH), "Hand model not found: " + HAND_MODEL_PATH);
    PalmDetector palm_detector(PALM_MODEL_PATH);
    HandPoseEstimator hand_estimator(HAND_MODEL_PATH);
         
    
    cv::VideoCapture capture;

    capture.open(DEVICE_ID, API_ID);
    assertFatal(capture.isOpened(), "Failed to open camera");
    capture.set(cv::CAP_PROP_BUFFERSIZE, 1);   // newest frame, not queued old ones
    capture.set(cv::CAP_PROP_FPS, 60);         // if the camera supports it
    
    
#ifdef CAM_CURSOR_DEV_MODE
    cv::namedWindow("Live cam");
    cv::setWindowProperty("Live cam", cv::WND_PROP_TOPMOST, 1);
#endif
    
    HandTracker hand_tracker{
        static_cast<int>(capture.get(cv::CAP_PROP_FRAME_WIDTH)),
        static_cast<int>(capture.get(cv::CAP_PROP_FRAME_HEIGHT)),
        palm_detector, 
        hand_estimator,
        capture
    };
    
    HandCursorController controller{
        static_cast<int>(capture.get(cv::CAP_PROP_FRAME_WIDTH)), 
        static_cast<int>(capture.get(cv::CAP_PROP_FRAME_HEIGHT))
    };
    
    TrayIcon tray{};

#ifdef CAM_CURSOR_DEV_MODE
    std::vector<float> fps_tracker_vector{};
    size_t fps_tracker_access_cnt = 0;
    fps_tracker_vector.reserve(INFO_VECTOR_MAX_SIZE);
#endif

    auto hotkey_success = RegisterHotKey(nullptr, LOCK_HOTKEY_ID, 
                                        MOD_ALT | MOD_CONTROL | MOD_NOREPEAT, L_KEY_CODE);
    assertFatal(hotkey_success, "RegisterHotkey failed");

    bool locked = false;

    while(!tray.isCloseInitiated())
    {
#ifdef CAM_CURSOR_DEV_MODE
auto lastFrameTime = std::chrono::steady_clock::now();
#endif

        locked = checkUserLocked(locked);

        // user locked the controls 
        if(locked) continue;

        auto hand = hand_tracker.recordHand();
        if(hand)
        {
            controller.mouseUpdateFromHand(*hand);
        }
        else
        {
            controller.mouseUpdateNoHand();
        }

#ifdef CAM_CURSOR_DEV_MODE
        // FPS of the whole loop (capture + detection + drawing), not just the models.
        auto now = std::chrono::steady_clock::now();
        float fps = 1.0f / std::chrono::duration<float>(now - lastFrameTime).count();
        lastFrameTime = now;
        
        infoVectorPush(fps_tracker_vector, fps_tracker_access_cnt, fps);

        auto vis = hand_tracker.getVisulizationFrame();
        if(hand)
        {
            // draw a debug circle
            cv::circle(vis, controller.getTrackingPoint(*hand), 10, {255,100,0},
                    controller.is_active() ? cv::FILLED : cv::LINE_4);
        }

        displayFps(vis, fps);
        
        cv::imshow("Live cam", vis);
        if(cv::waitKey(5) == ESC_KEY || cv::getWindowProperty("Live cam", cv::WND_PROP_VISIBLE) < 1)
        {
            spdlog::info("(ESC) Terminating...");
            break;
        }
#endif
    }
    if(tray.isCloseInitiated())
    {
        spdlog::info("(Tray) Terminating...");
    }


#ifdef CAM_CURSOR_DEV_MODE
    // double init so the sum doesn't overflow uint16_t
    auto average = [](const std::vector<float>& v) {
        return v.empty() ? 0.0 : std::accumulate(v.begin(), v.end(), 0.0) / static_cast<double>(v.size());
    };
    spdlog::info("Average fps: {}", average(fps_tracker_vector));
#endif 
    return 0;
}