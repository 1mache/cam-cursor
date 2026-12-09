#pragma once
#include <vector>
#include <chrono>
#include <optional>
#include <opencv2/opencv.hpp>
#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>
#include "OutputTranslation.hpp"

namespace camcursor
{

class HandCursorController
{
    using OptTimePoint = std::optional<std::chrono::steady_clock::time_point>;
public:    
    HandCursorController(int cam_width, int cam_height)
        :c_camw{static_cast<float>(cam_width)}, c_camh{static_cast<float>(cam_height)}
    {
        assert(cam_width > 0 && cam_height > 0 && "HandCursorController: bad cam size");
    }
    HandCursorController(const HandCursorController&) = delete;
    HandCursorController& operator=(const HandCursorController&) = delete;

    bool is_active()
    {
        return m_active;
    }  

    // returns the palm's center, taken from hand landmarks
    cv::Point2f getTrackingPoint(const std::vector<float>& handpose) const;

    // when extracts the input needed from hand data
    void mouseUpdateFromHand(const std::vector<float>& handpose);
    // when no hand was found 
    void mouseUpdateNoHand();
private:
    const float c_camw;
    const float c_camh;

    // remainder subpixel movement left from previous frame
    cv::Point2f m_movement_remainder  {};
    cv::Point2f m_prev_trackpoint_pos {};
    bool m_active                {false};
    bool m_prev_frame_active     {false};
    bool m_lmb_held              {false};
    bool m_rmb_held              {false};

    // set on the first frame the hand goes missing, cleared when it's found again
    OptTimePoint m_hand_lost_at {};
    // respectively set on the first frame of falling edge of m_{l/r}mb_held
    OptTimePoint m_lmb_lost_at  {};
    OptTimePoint m_rmb_lost_at  {};

    // Tweakables:
   
    static constexpr int LMB_PINCH_FINGER = INDEX_TIP;
    static constexpr int RMB_PINCH_FINGER = PINKY_TIP;
    // constant multiplier while scaled
    static constexpr float SENSETIVITY = 1.5f;
    // apply this much of the actual motion
    static constexpr float SMOOTHING_A = 0.4f;
    static_assert(SMOOTHING_A >= 0.0f and SMOOTHING_A <= 1.0f);
    // gain === multiplier based on velocity
    static constexpr float GAIN_MIN    = 0.5f;
    static constexpr float GAIN_MAX    = 2.f;
    static_assert(GAIN_MAX > GAIN_MIN);
    // velocity bounds of the hand on camera to calculate gain
    static constexpr float VELOCITY_HI = 90.f;
    static constexpr float VELOCITY_LO = 0.06f;
    static_assert(VELOCITY_HI > VELOCITY_LO);

    // how close fingertips need to be for a click to be registered.
    // this times palm size.
    static constexpr float CLICK_PINCH_ON          = 0.11f; 
    static constexpr float CLICK_PINCH_OFF         = 0.15f;
    static_assert(CLICK_PINCH_OFF > CLICK_PINCH_ON);

    // how long the hand may stay lost before the controller resets
    static constexpr auto HAND_LOST_TIME  = std::chrono::milliseconds(500);
    // how long the click must be recognized as let go befor m_{l/r}mb_held flags reset
    static constexpr auto CLICK_LOST_TIME = std::chrono::milliseconds(100);
    
    // describes what happens on the high edge of activation regardless of kind
    void activationHighEdge(cv::Point2f trackpoint_init);
    cv::Point2f smoothOutMotion(cv::Point2f trackpoint_pos) const;
    float calculateGain(cv::Point2f motionDelta) const;

    bool detectPinchClick(const std::vector<float>& handpose, 
                          int fingertip_id, bool click_held, OptTimePoint& click_lost_timestamp);

    bool detectHandJointsInsidePalm(const std::vector<float>& handpose, cv::Rect palm_bounds,
                                    const std::vector<int>& hand_joint_ids, 
                                    float scale_palm_bounds = 0.0f);
};

} // namespace camcursor
