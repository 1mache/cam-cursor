#pragma once
#include <vector>
#include <opencv2/opencv.hpp>
#include <opencv2/core.hpp>
#include <optional>
#include "PalmDetector.hpp"
#include "HandPoseEstimator.hpp"
#include "Utility.hpp"

namespace camcursor
{
class HandTracker
{
public:
    HandTracker(int cam_width, int cam_height, 
        PalmDetector& palm_detector, HandPoseEstimator& hand_estimator, cv::VideoCapture& capture)
        :c_camw(static_cast<float>(cam_width)), c_camh(static_cast<float>(cam_height)), 
        palm_detector(palm_detector), hand_estimator(hand_estimator), capture(capture)
        {
            assert(cam_width > 0 && cam_height > 0 && "HandTracker: bad cam size");

#ifdef CAM_CURSOR_DEV_MODE
            palm_inf_millis.reserve(INFO_VECTOR_MAX_SIZE);
            hand_inf_millis.reserve(INFO_VECTOR_MAX_SIZE);
#endif
        }

    HandTracker(const HandTracker&) = delete;
    HandTracker& operator=(const HandTracker&) = delete;

    std::optional<std::vector<float>> recordHand();

#ifdef CAM_CURSOR_DEV_MODE
    void    logInferenceStats();
    cv::Mat getVisulizationFrame();
#endif
private:
    const float c_camw; 
    const float c_camh; 

    // models for inferrence
    PalmDetector&      palm_detector;
    HandPoseEstimator& hand_estimator;
    // capturing device
    cv::VideoCapture&  capture;

    // hand kept from previous frame of the loop
    std::vector<float> prev_hand{};
    // palm from two frames ago, to know how the hand moved last frame
    std::vector<float> prev_prev_palm{};

#ifdef CAM_CURSOR_DEV_MODE
    std::vector<uint16_t> palm_inf_millis;
    std::vector<uint16_t> hand_inf_millis;

    size_t palm_inf_access_count{0};
    size_t hand_inf_access_count{0};

    // last frame with all the visualizations on it
    cv::Mat m_last_frame_vis;

    // used for performance measurement
    static constexpr size_t INFO_VECTOR_MAX_SIZE = 10000;
    // fills the vector by placing the element either at the end of v or at v[access_count % MAX_SIZE]
    template<typename T>
    void infoVectorPush(std::vector<T>& v, size_t& access_count, T t)
    {
        if(v.size() < INFO_VECTOR_MAX_SIZE)
        {
            v.push_back(t);    
        }
        else
        {
            v[access_count % INFO_VECTOR_MAX_SIZE] = t;
            ++access_count;
        }    
    }
#endif

    // how far ahead to predict the reused palm, as a fraction of last frame's movement
    static constexpr float CROP_LEAD = 0.8f;
};

// infers palm points from a known hand vector saving us the palm inference
std::vector<float> palmFromHand(const std::vector<float>& hand);
// gets the palm center
cv::Point2f palmCenter(const std::vector<float>& palm);
// shifts the palmer according to d (as a vector)
void shiftPalm(std::vector<float>& palm, cv::Point2f d);
} // namespace camcursor