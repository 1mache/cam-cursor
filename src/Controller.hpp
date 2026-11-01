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
        return _active;
    }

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

    cv::Point camToScreenPoint(cv::Point camPoint);

    const float c_camw;
    const float c_camh;

    bool _active     {false};
    bool _lmb_pressed{false};
    bool _rmb_pressed{false};
};