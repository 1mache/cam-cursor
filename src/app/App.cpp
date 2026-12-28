#include "App.hpp"
#include "utils/Utility.hpp"
#include "utils/Visualization.hpp"

#include <spdlog/spdlog.h>
#include <windows.h>

#include <chrono>
#include <numeric>
#include <utility>
#include <vector>

namespace camcursor
{
namespace
{
constexpr int LOCK_HOTKEY_ID = 1;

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
} // namespace

App::App(cv::VideoCapture&& capture)
    : m_hand_tracker{std::move(capture)},
      m_cursor_controller{m_hand_tracker.frameSize().width, m_hand_tracker.frameSize().height}
{
#ifdef CAM_CURSOR_DEV_MODE
    cv::namedWindow(DEV_WINDOW_NAME);
    cv::setWindowProperty(DEV_WINDOW_NAME, cv::WND_PROP_TOPMOST, 1);
#endif

    auto hotkey_success = RegisterHotKey(nullptr, LOCK_HOTKEY_ID, 
                                        MOD_ALT | MOD_CONTROL | MOD_NOREPEAT, L_KEY_CODE);
    assertFatal(hotkey_success, "RegisterHotkey failed");
}

void App::run()
{
#ifdef CAM_CURSOR_DEV_MODE
    std::vector<float> fps_tracker_vector{};
    size_t fps_tracker_access_cnt = 0;
    fps_tracker_vector.reserve(INFO_VECTOR_MAX_SIZE);
#endif

    bool locked = false;

    while(!m_tray.isCloseInitiated())
    {
#ifdef CAM_CURSOR_DEV_MODE
        auto lastFrameTime = std::chrono::steady_clock::now();
#endif

        locked = checkUserLocked(locked);

        // user locked the controls 
        if(locked) continue;

        auto hand = m_hand_tracker.recordHand();
        if(hand)
        {
            m_cursor_controller.mouseUpdateFromHand(*hand);
        }
        else
        {
            m_cursor_controller.mouseUpdateNoHand();
        }

#ifdef CAM_CURSOR_DEV_MODE
        // FPS of the whole loop (capture + detection + drawing), not just the models.
        auto now = std::chrono::steady_clock::now();
        float fps = 1.0f / std::chrono::duration<float>(now - lastFrameTime).count();
        lastFrameTime = now;
        
        infoVectorPush(fps_tracker_vector, fps_tracker_access_cnt, fps);

        auto vis = m_hand_tracker.getVisulizationFrame();
        if(hand)
        {
            // draw a debug circle
            cv::circle(vis, m_cursor_controller.getTrackingPoint(*hand), 10, {255,100,0},
                    m_cursor_controller.is_active() ? cv::FILLED : cv::LINE_4);
        }

        displayFps(vis, fps);
        
        cv::imshow(DEV_WINDOW_NAME, vis);
        if(cv::waitKey(5) == ESC_KEY || cv::getWindowProperty(DEV_WINDOW_NAME, cv::WND_PROP_VISIBLE) < 1)
        {
            spdlog::info("(ESC) Terminating...");
            break;
        }
#endif
    }
    if(m_tray.isCloseInitiated())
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
}
} // namespace camcursor
