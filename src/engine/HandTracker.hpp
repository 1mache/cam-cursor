#pragma once
#include <vector>
#include <opencv2/opencv.hpp>
#include <opencv2/core.hpp>
#include <optional>
#include <utility>
#include "inference/PalmDetector.hpp"
#include "inference/HandPoseEstimator.hpp"
#include "utils/Utility.hpp"

namespace camcursor
{
class HandTracker
{
public:
    // loads the models and takes ownership of the camera
    explicit HandTracker(cv::VideoCapture&& capture)
        :palm_detector(requirePath(PALM_MODEL_PATH)), 
        hand_estimator(requirePath(HAND_MODEL_PATH)), 
        capture(std::move(capture))
        {
#ifdef CAM_CURSOR_DEV_MODE
            palm_inf_millis.reserve(INFO_VECTOR_MAX_SIZE);
            hand_inf_millis.reserve(INFO_VECTOR_MAX_SIZE);
#endif
        }

    HandTracker(const HandTracker&) = delete;
    HandTracker& operator=(const HandTracker&) = delete;

    std::optional<std::vector<float>> recordHand();

    // size of the camera frames
    cv::Size frameSize() const
    {
        return {static_cast<int>(capture.get(cv::CAP_PROP_FRAME_WIDTH)),
                static_cast<int>(capture.get(cv::CAP_PROP_FRAME_HEIGHT))};
    }

#ifdef CAM_CURSOR_DEV_MODE
    void    logInferenceStats();
    cv::Mat getVisulizationFrame();
#endif
private:
    // models for inferrence
    PalmDetector      palm_detector;
    HandPoseEstimator hand_estimator;
    // capturing device
    cv::VideoCapture  capture;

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
#endif

    // MODEL_DIR is set by CMake to <repo>/models, so the exe finds the models
    // no matter which directory it is started from.
    static constexpr const char* PALM_MODEL_PATH = MODEL_DIR "/palm_detection_mediapipe_2023feb.onnx";
    static constexpr const char* HAND_MODEL_PATH = MODEL_DIR "/handpose_estimation_mediapipe_2023feb.onnx";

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