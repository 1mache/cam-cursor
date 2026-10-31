#include <opencv2/opencv.hpp>
#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>
#include <opencv2/highgui.hpp>
#include <windows.h>

#include <cassert>
#include <iostream>
#include <numeric>

#include "Constants.hpp"
#include "HandPoseEstimator.hpp"
#include "OutputTranslation.hpp"
#include "PalmDetector.hpp"
#include "RAIIClock.hpp"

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

            zoomInOnHand(hand, vis);

            cv::Rect palm_bounds  = getPalmBoundingBox(palm);
            cv::Point3i thumb_tip = getHandJointCoords(hand, THUMB_JOINT3);

            bool active = false;
            if(palm_bounds.y < thumb_tip.y && thumb_tip.y < palm_bounds.y + palm_bounds.height
            && palm_bounds.x < thumb_tip.x && thumb_tip.x < palm_bounds.x + palm_bounds.width)
            {
                if(!active)
                {
                    active = true;
                    std::cout << "Active!" << '\n';

                }
            }
            else
            {
                active = false;
                std::cout << "Inactive. Awaiting gesture" << '\n';
            }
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
