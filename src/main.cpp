#include <opencv2/opencv.hpp>
#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>
#include <opencv2/highgui.hpp>
#include <windows.h>

#include <cassert>
#include <filesystem>
#include <iostream>
#include <numeric>

#include "Constants.hpp"
#include "HandPoseEstimator.hpp"
#include "Controller.hpp"
#include "PalmDetector.hpp"
#include "RAIIClock.hpp"
#include "Utility.hpp"

// default camera
static constexpr int DEVICE_ID = 0;
static constexpr int API_ID    = cv::CAP_ANY;
static constexpr int ESC_KEY   = 27;

static constexpr int PIC_IN_PIC_DIMS = 160;

// MODEL_DIR is set by CMake to <repo>/models, so the exe finds the models
// no matter which directory it is started from.
static const std::string PALM_MODEL_PATH = MODEL_DIR "/palm_detection_mediapipe_2023feb.onnx";
static const std::string HAND_MODEL_PATH = MODEL_DIR "/handpose_estimation_mediapipe_2023feb.onnx";

void zoomInOnHand(std::vector<float>& hand, cv::Mat& vis);

int main()
{
    // to get cursor position in raw pixels
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); // Win10 1703+

    // readNet throws on a missing file; check first for a readable message
    assertFatal(std::filesystem::exists(PALM_MODEL_PATH), "Palm model not found: " + PALM_MODEL_PATH);
    assertFatal(std::filesystem::exists(HAND_MODEL_PATH), "Hand model not found: " + HAND_MODEL_PATH);
    PalmDetector palmDetector(PALM_MODEL_PATH);
    HandPoseEstimator handEstimator(HAND_MODEL_PATH);

    cv::Mat frame;
    cv::VideoCapture capture;

    capture.open(DEVICE_ID, API_ID);
    assertFatal(capture.isOpened(), "Failed to open camera");
    capture.set(cv::CAP_PROP_BUFFERSIZE, 1);   // newest frame, not queued old ones
    capture.set(cv::CAP_PROP_FPS, 60);         // if the camera supports it
    
    auto lastFrameTime = std::chrono::steady_clock::now();
    
    std::vector<uint16_t> palm_inf_millis;
    palm_inf_millis.reserve(10000);
    std::vector<uint16_t> hand_inf_millis;
    hand_inf_millis.reserve(10000);
    
    Controller controller{
        static_cast<int>(capture.get(cv::CAP_PROP_FRAME_WIDTH)), 
        static_cast<int>(capture.get(cv::CAP_PROP_FRAME_HEIGHT))
    };

    while(true)
    {
        capture.read(frame);
        assertFatal(!frame.empty(), "Blank frame read from camera");

        // Mirror so moving your hand right moves it right on screen.
        // Detect on the mirrored frame so drawn results line up with it.
        cv::Mat ff;
        cv::flip(frame, ff, 1);
    
        // Two stages: find palms, then estimate the full hand around each one.
        std::vector<std::vector<float>> hands;
        std::vector<std::vector<float>> palms;
        int64_t palm_duration{0};
        {
            RAIIClock clock{&palm_duration};
            palms = palmDetector.infer(ff);
        }
        if(!palms.empty())
        {
            palm_inf_millis.push_back(static_cast<uint16_t>(palm_duration));
        }
        
        for(const auto& palm : palms)
        {
            int64_t hand_duration{0};
            auto hand = [&] {
                RAIIClock clock{&hand_duration};
                return handEstimator.infer(ff, palm);
            }();
            hand_inf_millis.push_back(static_cast<uint16_t>(hand_duration));

            if(hand)
            {
                hands.push_back(*hand);
            }
        }

        // FPS of the whole loop (capture + detection + drawing), not just the models.
        auto now = std::chrono::steady_clock::now();
        float fps = 1.0f / std::chrono::duration<float>(now - lastFrameTime).count();
        lastFrameTime = now;

        cv::Mat vis = visualizeHands(ff, hands, false, fps);
        if(!hands.empty())
        {
            auto& hand = hands[0];
            auto& palm = palms[0];

            // zoomInOnHand(hand, vis);
            
            controller.mouseUpdateFromHand(palm, hand);
            // draw a debug circle 
            cv::circle(vis, controller.getTrackingPoint(hand), 10, cv::Scalar{255,100,0}, 
                        controller.is_active() ? cv::FILLED : cv::LINE_4);
        }
        else
        {
            controller.mouseUpdateNoHand();
        }
        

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
              << "Avg hand inference: " << average(hand_inf_millis) << " ms\n";
    return 0;
}

void zoomInOnHand(std::vector<float>& hand, cv::Mat& vis)
{
    assert(hand.size() == HAND_VEC_SIZE && "zoomInOnHand: bad hand vector size");
    auto x = hand[BOX_X1], y = hand[BOX_Y1], w = hand[BOX_X2] - x, h = hand[BOX_Y2] - y;
    cv::Rect2f hand_rect{x, y, w, h};
    // trim to window rect (model can guess out of bounds)
    hand_rect &= {0, 0, float(vis.cols), float(vis.rows)};
    // roi - region of interest
    cv::Mat hand_roi = vis(cv::Rect(hand_rect));
    if (!hand_roi.empty())
    {
        cv::Mat show_roi{};
        // resize to picture in picture size
        auto dim = PIC_IN_PIC_DIMS;
        cv::resize(hand_roi, show_roi, cv::Size(dim, dim));
        show_roi.copyTo(vis(cv::Rect{vis.cols - dim, 0, dim, dim}));
    }
}
