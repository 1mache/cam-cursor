#include <opencv2/opencv.hpp>
#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>
#include <opencv2/highgui.hpp>
#include <windows.h>

#include <chrono>
#include <iostream>
#include <numeric>

#include "HandPoseEstimator.hpp"
#include "PalmDetector.hpp"

// default camera
static constexpr int DEVICE_ID = 0;
static constexpr int API_ID    = cv::CAP_ANY;
static constexpr int ESC_KEY   = 27;

// MODEL_DIR is set by CMake to <repo>/models, so the exe finds the models
// no matter which directory it is started from.
static const std::string PALM_MODEL_PATH = MODEL_DIR "/palm_detection_mediapipe_2023feb.onnx";
static const std::string HAND_MODEL_PATH = MODEL_DIR "/handpose_estimation_mediapipe_2023feb.onnx";

int main()
{
    using std::chrono::milliseconds;

    PalmDetector palmDetector(PALM_MODEL_PATH);
    HandPoseEstimator handEstimator(HAND_MODEL_PATH);

    cv::Mat frame;
    cv::VideoCapture capture;

    capture.open(DEVICE_ID, API_ID);
    if(!capture.isOpened())
    {
        std::cout << "Error: failed to open camera\n";
        return EXIT_FAILURE;
    }

    auto lastFrameTime = std::chrono::steady_clock::now();

    std::vector<uint16_t> palm_inf_millis;
    palm_inf_millis.reserve(10000);
    std::vector<uint16_t> hand_inf_millis;
    hand_inf_millis.reserve(10000);
    std::vector<uint16_t> vis_millis;
    vis_millis.reserve(10000);

    while(true)
    {
        capture.read(frame);
        if(frame.empty())
        {
            std::cout << "Error: blank frame read\n";
            return EXIT_FAILURE;
        }

        // Mirror so moving your hand right moves it right on screen.
        // Detect on the mirrored frame so drawn results line up with it.
        cv::Mat ff;
        cv::flip(frame, ff, 1);

        // Two stages: find palms, then estimate the full hand around each one.
        std::vector<std::vector<float>> hands;
        auto t1 = std::chrono::high_resolution_clock::now();
        std::vector<std::vector<float>> palms = palmDetector.infer(ff);
        auto t2 = std::chrono::high_resolution_clock::now();
        auto palm_ms_int = std::chrono::duration_cast<milliseconds>(t2-t1);
        if(!palms.empty())
        {
            palm_inf_millis.push_back(static_cast<uint16_t>(palm_ms_int.count()));
        }
        
        for(const auto& palm : palms)
        {
            auto t3 = std::chrono::high_resolution_clock::now(); 
            if(auto hand = handEstimator.infer(ff, palm))
            {
                auto t4 = std::chrono::high_resolution_clock::now();
                auto hand_ms_int = std::chrono::duration_cast<milliseconds>(t4-t3);
                hand_inf_millis.push_back(static_cast<uint16_t>(hand_ms_int.count()));
                hands.push_back(*hand);
            }
        }

        // FPS of the whole loop (capture + detection + drawing), not just the models.
        auto now = std::chrono::steady_clock::now();
        float fps = 1.0f / std::chrono::duration<float>(now - lastFrameTime).count();
        lastFrameTime = now;

        auto t5 = std::chrono::high_resolution_clock::now();
        cv::Mat vis = visualizeHands(ff, hands, false, fps);
        auto t6 = std::chrono::high_resolution_clock::now();
        auto vis_ms_int = std::chrono::duration_cast<milliseconds>(t6-t5);
        vis_millis.push_back(static_cast<uint16_t>(vis_ms_int.count()));

        cv::imshow("Live cam", vis);
        if(cv::waitKey(5) == ESC_KEY || cv::getWindowProperty("Live cam", cv::WND_PROP_VISIBLE) < 1)
        {
            std::cout << "Terminating\n"; 
            break;
        }
    }

    // double init so the sum doesn't overflow uint16_t
    auto average = [](const std::vector<uint16_t>& v) {
        return v.empty() ? 0.0 : std::accumulate(v.begin(), v.end(), 0.0) / static_cast<double>(v.size());
    };
    std::cout << "Avg palm inference: " << average(palm_inf_millis) << " ms\n"
              << "Avg hand inference: " << average(hand_inf_millis) << " ms\n"
              << "Avg visualization:  " << average(vis_millis) << " ms\n";

    return 0;
}
