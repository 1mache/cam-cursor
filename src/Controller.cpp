#include "Controller.hpp"
#include "Utility.hpp"
#include <windows.h>
#include <cmath>

namespace
{
/* GetCursorPos returns position on virtual desktop space (can be negative),
   SendInput expects them as normalized in [0...65535]. not virtual pixels. 
   This function translates 
*/

void calcVirtualInputPosition(int x_px, int y_px, INPUT& input)
{
    constexpr LONG norm     = 65536LL;
    constexpr LONG halfnorm = norm/2;

    const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    // calculate normalized coordinates. + 0.5f for pixel allignment. 0.5f * norm = halfnorm
    input.mi.dx      = static_cast<LONG>((norm * (x_px - vx) + halfnorm) / vw);
    input.mi.dy      = static_cast<LONG>((norm * (y_px - vy) + halfnorm) / vh);
    input.mi.dwFlags |= MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
}

RECT getMonitorRect(POINT cursorpos)
{
    HMONITOR mon = MonitorFromPoint(cursorpos, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi); // required by the API
    GetMonitorInfo(mon, &mi);

    return mi.rcMonitor;
}

bool detectActivation(const std::vector<float>& handpose, const std::vector<float>& palm)
{     
    // max difference between degrees of palm and thumb to activate
    static constexpr double MAX_ANGLE_DIFF = 0.17453292; // about 10 degrees

    auto thumb_top   = getHandJointCoords(handpose, THUMB_JOINT3);
    auto thumb_mid   = getHandJointCoords(handpose, THUMB_JOINT2);
    auto palm_base   = getPalmJointCoords(palm, PALM_BASE);
    // middle of the fingers zone coord
    auto middle_base = (getPalmJointCoords(palm, MIDDLE_FINGER_BASE) 
                      + getPalmJointCoords(palm, RING_FINGER_BASE))
                      * 0.5f;
    
    double palm_angle  = std::atan2(static_cast<double>(middle_base.y - palm_base.y), 
                                    static_cast<double>(middle_base.x - palm_base.x));
    double thumb_angle = std::atan2(static_cast<double>(thumb_top.y - thumb_mid.y), 
                                    static_cast<double>(thumb_top.x - thumb_mid.x));
    
    return std::abs(palm_angle - thumb_angle) < MAX_ANGLE_DIFF;
}

bool detectLeftClick(const std::vector<float>& handpose, const cv::Rect palm_bounds)
{
    auto indx_tip = getHandJointCoords(handpose, INDEX_TIP);
    return point_in_bounds(indx_tip, palm_bounds);
}

bool detectRightClick(const std::vector<float>& handpose, const cv::Rect palm_bounds)
{
    auto middl_tip = getHandJointCoords(handpose, MIDDL_TIP);
    return point_in_bounds(middl_tip, palm_bounds);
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

void Controller::updateState(const std::vector<float>& palm,
                          const std::vector<float>& handpose)
{
    auto palm_bounds  = getPalmBoundingBox(palm);
    // another variable to detect activation from off to on
    bool activate    = detectActivation(handpose, palm);
    bool left_click  = detectLeftClick(handpose, palm_bounds);
    bool right_click = detectRightClick(handpose, palm_bounds);

    if(!m_active and activate)
    {
        // no movement on frame of activation, prev == curr
        m_prev_trackpoint_pos = getTrackingPoint(palm);
        m_remainder = {};
    }
    m_active = activate;

    if(m_active)
    {
        auto trackpoint_pos = getTrackingPoint(palm);
        // only go alpha times the distance (alpha is in [0,1] )
        auto smoothed_trackpoint_pos = smoothOutMotion(trackpoint_pos);
        // camera delta movemetnt 
        float delta_c_x = smoothed_trackpoint_pos.x - m_prev_trackpoint_pos.x;
        float delta_c_y = smoothed_trackpoint_pos.y - m_prev_trackpoint_pos.y;
        const float gain = calculateGain({delta_c_x, delta_c_y});

        POINT cursorpos;
        GetCursorPos(&cursorpos);

        const RECT& r = getMonitorRect(cursorpos);
        float monW = static_cast<float>(r.right - r.left);

        float scale_factor = (monW / c_camw) * SENSETIVITY;
        // screen delta movement
        auto delta_s_x = delta_c_x * scale_factor * gain + m_remainder.x;
        auto delta_s_y = delta_c_y * scale_factor * gain + m_remainder.y;

        const float step_x = std::floor(delta_s_x);   // whole pixels to move
        const float step_y = std::floor(delta_s_y);
        m_remainder.x = delta_s_x - step_x;            // fraction kept for next frame, in [0,1)
        m_remainder.y = delta_s_y - step_y;


        INPUT in{};
        in.type = INPUT_MOUSE;

        calcVirtualInputPosition(cursorpos.x + static_cast<int>(step_x),
                                 cursorpos.y + static_cast<int>(step_y),
                                 in);
        
        // left click is being pressed
        if (left_click != m_lmb_held)
        {
            in.mi.dwFlags |= left_click ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
        }
        if (right_click != m_rmb_held)
        {
            in.mi.dwFlags |= right_click ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP;
        }

        // TODO: check failure
        SendInput(1, &in, sizeof(INPUT));
                 
        m_prev_trackpoint_pos = smoothed_trackpoint_pos;
        m_lmb_held = left_click;
        m_rmb_held = right_click;
    }
    else
    {
        if(m_lmb_held || m_rmb_held) // deactivate buttons that were held
        {
            INPUT in{};
            in.type = INPUT_MOUSE;
            if(m_lmb_held) in.mi.dwFlags |= MOUSEEVENTF_LEFTUP;
            if(m_rmb_held) in.mi.dwFlags |= MOUSEEVENTF_RIGHTUP;

            // TODO: check failure
            SendInput(1, &in, sizeof(INPUT));
            
            m_lmb_held = m_rmb_held = false;
        }
    }
}

cv::Point2f Controller::smoothOutMotion(cv::Point2f trackpoint_pos) const
{
    // TODO: try one euro algorithm
    return m_prev_trackpoint_pos + SMOOTHING_A * (trackpoint_pos - m_prev_trackpoint_pos);
}

float Controller::calculateGain(cv::Point2f motionDelta) const
{
    auto velocity = std::hypot(motionDelta.x, motionDelta.y);
    auto vel_multiplier = std::clamp((velocity - VELOCITY_LO)/(VELOCITY_HI - VELOCITY_LO), 0.f, 1.f);

    return GAIN_MIN + (GAIN_MAX - GAIN_MIN) * vel_multiplier;
}
