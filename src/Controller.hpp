#pragma once
#include <vector>
#include <opencv2/opencv.hpp>
#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>
#include "OutputTranslation.hpp"

class Controller
{
public:    
    Controller(int cam_width, int cam_height)
        :c_camw{static_cast<float>(cam_width)}, c_camh{static_cast<float>(cam_height)}
    {}

    bool is_active()
    {
        return m_active;
    } 

    // to be called when active. returns the palms center
    cv::Point2f getTrackingPoint(const std::vector<float>& palm) const;

    void setState(const std::vector<float>& palm, const std::vector<float>& handpose);

    void translateState()
    {
        /* TODO:
            record some point position in setState as the cursor position webcam coords
            translate to screen coords
            put the cursor there
        */
        return;
    }
private:
    const float c_camw;
    const float c_camh;

    // remainder subpixel movement left from previous frame
    cv::Point2f m_remainder           {};
    cv::Point2f m_prev_trackpoint_pos {};
    cv::Point2f m_smoothed_trackpoint {};
    bool m_active                {false};
    bool m_lmb_pressed           {false};
    bool m_rmb_pressed           {false};

    static constexpr float SENSETIVITY = 1.5f;
    static constexpr float SMOOTHING_A = 0.4f;
    static_assert(SMOOTHING_A >= 0.0f and SMOOTHING_A <= 1.0f);
};