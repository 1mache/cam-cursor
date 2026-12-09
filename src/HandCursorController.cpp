#include "HandCursorController.hpp"
#include "Utility.hpp"
#include "OutputTranslation.hpp"
#include <windows.h>
#include <cmath>

namespace camcursor
{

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
}

cv::Point2f HandCursorController::getTrackingPoint(const std::vector<float>& handpose) const
{
    // wrist + index and pinky knuckles stay put when fingertips curl. take their average 
    cv::Point3f c = (getHandJointCoords(handpose, WRIST)
                   + getHandJointCoords(handpose, INDEX_BASE)
                   + getHandJointCoords(handpose, PINKY_BASE)) / 3.f;
    return {c.x, c.y};
}

void HandCursorController::mouseUpdateFromHand(const std::vector<float>& handpose)
{
    m_hand_lost_at.reset();

    INPUT in{};
    in.type = INPUT_MOUSE;

    // ACTIVATION: 
    auto palm_bounds    = getPalmBoundsNoThumb(handpose);
    bool activation_req = detectHandJointsInsidePalm(handpose, palm_bounds,  
                                                     {INDEX_TIP, MIDDL_TIP, RING_TIP, PINKY_TIP}, 1.33f);
    
    // rising edge
    if(!m_prev_frame_active && activation_req)
    {
        activationHighEdge(getTrackingPoint(handpose));
        m_active = !m_active; // toggle
    }
    m_prev_frame_active = activation_req;

    // MOVEMENT:
    if(m_active)
    {
        auto trackpoint_pos = getTrackingPoint(handpose);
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
        auto delta_s_x = delta_c_x * scale_factor * gain + m_movement_remainder.x;
        auto delta_s_y = delta_c_y * scale_factor * gain + m_movement_remainder.y;

        const float step_x = std::floor(delta_s_x);   // whole pixels to move
        const float step_y = std::floor(delta_s_y);
        m_movement_remainder.x = delta_s_x - step_x;            // fraction kept for next frame, in [0,1)
        m_movement_remainder.y = delta_s_y - step_y;

        calcVirtualInputPosition(cursorpos.x + static_cast<int>(step_x),
                                 cursorpos.y + static_cast<int>(step_y),
                                 in);

        m_prev_trackpoint_pos = smoothed_trackpoint_pos;
    }
    
    // CLICKING:
    bool left_click  = detectPinchClick(handpose, INDEX_TIP, m_lmb_held, m_lmb_lost_at);
    bool right_click = detectPinchClick(handpose, PINKY_TIP, m_rmb_held, m_rmb_lost_at);
    
    // mouse button clicks
    if (left_click != m_lmb_held)
    {
        in.mi.dwFlags |= left_click ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
    }
    if (right_click != m_rmb_held)
    {
        in.mi.dwFlags |= right_click ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP;
    }
    
    if (SendInput(1, &in, sizeof(INPUT)) != 0)
    {
        // system registered the click. if not it will on the next one
        m_lmb_held = left_click;
        m_rmb_held = right_click;
    }
}

void HandCursorController::mouseUpdateNoHand()
{
    // grace period: fast motion often loses the hand for a few frames, keep state until it's back
    const auto now = std::chrono::steady_clock::now();
    if(!m_hand_lost_at)
        m_hand_lost_at = now;
    if(now - *m_hand_lost_at < HAND_LOST_TIME)
        return;

    m_active = false;
    m_prev_frame_active = false;

    if(m_lmb_held || m_rmb_held)
    {
        // we need to deactivate both held MBs
        INPUT in{};
        in.type = INPUT_MOUSE;
        if(m_lmb_held) in.mi.dwFlags |= MOUSEEVENTF_LEFTUP;
        if(m_rmb_held) in.mi.dwFlags |=  MOUSEEVENTF_RIGHTUP;
        if(SendInput(1, &in, sizeof(INPUT)) != 0)
        {
            m_lmb_held = false;
            m_rmb_held = false;
        }
    }
}

void HandCursorController::activationHighEdge(cv::Point2f trackpoint_init)
{
    m_prev_trackpoint_pos = trackpoint_init;
    m_movement_remainder = {};
}

cv::Point2f HandCursorController::smoothOutMotion(cv::Point2f trackpoint_pos) const
{
    return m_prev_trackpoint_pos + SMOOTHING_A * (trackpoint_pos - m_prev_trackpoint_pos);
}

float HandCursorController::calculateGain(cv::Point2f motionDelta) const
{
    auto velocity = std::hypot(motionDelta.x, motionDelta.y);
    auto vel_multiplier = std::clamp((velocity - VELOCITY_LO)/(VELOCITY_HI - VELOCITY_LO), 0.f, 1.f);

    return GAIN_MIN + (GAIN_MAX - GAIN_MIN) * vel_multiplier;
}

bool HandCursorController::detectPinchClick(const std::vector<float>& handpose, 
                                int fingertip_id, bool click_held, OptTimePoint& click_lost_timestamp)
{
    auto hand = getHandJointCoords(handpose, WRIST) - getHandJointCoords(handpose, MIDDL_BASE);
    auto pinch_diff = getHandJointCoords(handpose, THUMB_TIP) - getHandJointCoords(handpose, fingertip_id);
    // harder to release than to press
    const float pinch_distance  = std::hypot(pinch_diff.x, pinch_diff.y);
    const float threshold       = (click_held ? CLICK_PINCH_OFF : CLICK_PINCH_ON) * std::hypot(hand.x, hand.y);
    
    if(pinch_distance <= threshold)
    {
        click_lost_timestamp.reset();
        return true;
    }
    if(click_held) // only if it was held in the first place
    {
        // then it was lost
        const auto now = std::chrono::steady_clock::now();
        if(!click_lost_timestamp)
            click_lost_timestamp = now;
        
        if(now - *click_lost_timestamp < CLICK_LOST_TIME)
            return true; // still isnt truly lost
    
        click_lost_timestamp.reset(); // hand truly lost
    }

    return false;
}

bool HandCursorController::detectHandJointsInsidePalm(const std::vector<float>& handpose,
                                            cv::Rect                  palm_bounds,
                                            const std::vector<int>&   hand_joint_ids,
                                            float scale_palm_bounds)
{
    assert(scale_palm_bounds >= 0.0f && "detectHandJointsInsidePalm: negative scale");

    if(scale_palm_bounds > 0.0f)
    {
        palm_bounds = scale_rect(palm_bounds, scale_palm_bounds);
    }

    for(auto j_id : hand_joint_ids)
    {
        if(!pointInRect(getHandJointCoords(handpose, j_id), palm_bounds))
            return false;
    }

    return true;
}

} // namespace camcursor
