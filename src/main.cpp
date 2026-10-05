#include <opencv2/opencv.hpp>
#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>
#include <opencv2/highgui.hpp>
#include <windows.h>

#include <chrono>
#include <iostream>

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
        for(const auto& palm : palmDetector.infer(ff))
        {
            if(auto hand = handEstimator.infer(ff, palm))
            {
                hands.push_back(*hand);
            }
        }

        // FPS of the whole loop (capture + detection + drawing), not just the models.
        auto now = std::chrono::steady_clock::now();
        float fps = 1.0f / std::chrono::duration<float>(now - lastFrameTime).count();
        lastFrameTime = now;

        cv::imshow("Live cam", visualizeHands(ff, hands, false, fps));
        if(cv::waitKey(5) == ESC_KEY)
        {
            std::cout << "Esc pressed. Terminating.";
            break;
        }
    }

    return 0;
}
