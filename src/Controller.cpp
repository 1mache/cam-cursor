#include "Controller.hpp"
#include "Utility.hpp"
#include <windows.h>

namespace
{
static constexpr int SCREEN_W = 1920;
static constexpr int SCREEN_H = 1080;

bool moveCursorTo(int x_px, int y_px)
{
    constexpr LONG norm     = 65536LL;
    constexpr LONG halfnorm = norm/2;

    const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    INPUT in{};
    in.type       = INPUT_MOUSE;
    // calculate normalized coordinates. + 0.5f for pixel allignment. 0.5f * norm = halfnorm
    in.mi.dx      = static_cast<LONG>((norm * (x_px - vx) + halfnorm) / vw);
    in.mi.dy      = static_cast<LONG>((norm * (y_px - vy) + halfnorm) / vh);
    in.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;

    return SendInput(1, &in, sizeof(INPUT)) == 1;
}
}

cv::Point2f Controller::getTrackingPoint(const std::vector<float>& palm) const
{
    return
        {
            palm[BOX_X1] + (palm[BOX_X2] - palm[BOX_X1]) / 2.0f,
            palm[BOX_Y1] + (palm[BOX_Y2] - palm[BOX_Y1]) / 2.0f
        };
}

void Controller::setState(const std::vector<float>& palm,
                          const std::vector<float>& handpose)
{
    auto palm_bounds  = getPalmBoundingBox(palm);
    auto thumb_top    = getHandJointCoords(handpose, THUMB_JOINT3);
    auto thumb_mid    = getHandJointCoords(handpose, THUMB_JOINT2);

    // another variable to detect activation from off to on
    bool activate = point_in_bounds(thumb_top, palm_bounds) &&
                    point_in_bounds(thumb_mid, palm_bounds);

    if(!m_active and activate)
    {
        // no movement on frame of activation, prev == curr
        m_prev_trackpoint_pos = getTrackingPoint(palm);
        m_smoothed_trackpoint = m_prev_trackpoint_pos;
        m_remainder = {};
    }
    m_active = activate;

    if(m_active)
    {
        auto trackpoint_pos = getTrackingPoint(palm);
        // only go alpha times the distance (alpha is in [0,1] )
        m_smoothed_trackpoint += SMOOTHING_A * (trackpoint_pos - m_smoothed_trackpoint);
        // camera delta movemetnt 
        float delta_c_x = m_smoothed_trackpoint.x - m_prev_trackpoint_pos.x;
        float delta_c_y = m_smoothed_trackpoint.y - m_prev_trackpoint_pos.y;

        POINT cursorpos;
        GetCursorPos(&cursorpos);
        float cursor_x = static_cast<float>(cursorpos.x);
        float cursor_y = static_cast<float>(cursorpos.y);

        HMONITOR mon = MonitorFromPoint(cursorpos, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi); // required by the API
        GetMonitorInfo(mon, &mi);

        const RECT& r = mi.rcMonitor;
        float monW = static_cast<float>(r.right - r.left);

        float scale_factor = (monW / c_camw) * SENSETIVITY;
        // screen delta movement
        auto delta_s_x = delta_c_x * scale_factor + m_remainder.x;
        auto delta_s_y = delta_c_y * scale_factor + m_remainder.y;

        const float step_x = std::floor(delta_s_x);   // whole pixels to move
        const float step_y = std::floor(delta_s_y);
        m_remainder.x = delta_s_x - step_x;            // fraction kept, in [0,1)
        m_remainder.y = delta_s_y - step_y;

        moveCursorTo(cursorpos.x + static_cast<int>(step_x),
                     cursorpos.y + static_cast<int>(step_y));
                     
        m_prev_trackpoint_pos = m_smoothed_trackpoint;
    }
}
