#pragma once
#include <vector>
#include <opencv2/opencv.hpp>
#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>
#include "OutputTranslation.hpp"

class Controller
{
public:    
    Controller() = default;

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


    bool _active     {false};
    bool _lmb_pressed{false};
    bool _rmb_pressed{false};
};