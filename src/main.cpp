#include <opencv2/opencv.hpp>
#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>
#include <opencv2/highgui.hpp>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <windows.h>

#include <cassert>
#include <filesystem>
#include <numeric>

#include "Constants.hpp"
#include "HandPoseEstimator.hpp"
#include "HandCursorController.hpp"
#include "PalmDetector.hpp"
#include "RAIIClock.hpp"
#include "Utility.hpp"
#include "Visualization.hpp"

namespace camcursor
{

// default camera
static constexpr int DEVICE_ID = 0;
static constexpr int API_ID    = cv::CAP_ANY;
static constexpr int ESC_KEY   = 27;

static constexpr int INFO_VECTOR_MAX_SIZE = 10000;

template<typename T>
void info_vector_push(std::vector<T>& v, T t)
{
    if(v.size() >= INFO_VECTOR_MAX_SIZE)
        return;

    v.push_back(t);    
}

void loggerInit()
{
    auto log_console = std::make_shared<spdlog::sinks::stderr_color_sink_mt>();
    auto log_file    = std::make_shared<spdlog::sinks::basic_file_sink_mt>("logs/cam-cursor.log", true);

    auto logger = std::make_shared<spdlog::logger>("cam-cursor", spdlog::sinks_init_list{log_console, log_file});
    spdlog::set_default_logger(logger);
    spdlog::flush_on(spdlog::level::warn);
    spdlog::set_pattern("[%H:%M:%S.%e] [%^%l%$] %v");

    #ifdef DEBUG
    // by default its info
        spdlog::set_level(spdlog::level::debug);
    #endif
}

// MODEL_DIR is set by CMake to <repo>/models, so the exe finds the models
// no matter which directory it is started from.
static const std::string PALM_MODEL_PATH = MODEL_DIR "/palm_detection_mediapipe_2023feb.onnx";
static const std::string HAND_MODEL_PATH = MODEL_DIR "/handpose_estimation_mediapipe_2023feb.onnx";

// how far ahead to predict the reused palm, as a fraction of last frame's movement
static constexpr float CROP_LEAD = 0.8f;

std::vector<float> palmFromHand(const std::vector<float>& hand);
cv::Point2f palmCenter(const std::vector<float>& palm);
void shiftPalm(std::vector<float>& palm, cv::Point2f d);

} // namespace camcursor

int main()
{
    using namespace camcursor;

    loggerInit();

    std::vector<uint16_t> palm_inf_millis;
    palm_inf_millis.reserve(INFO_VECTOR_MAX_SIZE);
    std::vector<uint16_t> hand_inf_millis;
    hand_inf_millis.reserve(INFO_VECTOR_MAX_SIZE);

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
    
    cv::namedWindow("Live cam");
    cv::setWindowProperty("Live cam", cv::WND_PROP_TOPMOST, 1);
    
    auto lastFrameTime = std::chrono::steady_clock::now();
    
    HandCursorController controller{
        static_cast<int>(capture.get(cv::CAP_PROP_FRAME_WIDTH)), 
        static_cast<int>(capture.get(cv::CAP_PROP_FRAME_HEIGHT))
    };

    // hand kept from previous frame of the loop
    std::vector<float> prev_hand{};
    // palm from two frames ago, to know how the hand moved last frame
    std::vector<float> prev_prev_palm{};
    while(true)
    {
        capture.read(frame);
        assertFatal(!frame.empty(), "Blank frame read from camera");
        
        cv::Scalar palm_circle_color{255,100,0}; // blue
        
        // Mirror so moving your hand right moves it right on screen.
        // Detect on the mirrored frame so drawn results line up with it.
        cv::Mat ff;
        cv::flip(frame, ff, 1);
        
        // Two stages: find palms, then estimate the full hand around each one.
        std::vector<std::vector<float>> hands{};
        std::vector<std::vector<float>> palms{};
        
        // if there was a previous frame
        if(!prev_hand.empty())
        {
            auto palm = palmFromHand(prev_hand);
            // predict where the palm is this frame: assume it keeps last frame's movement
            if(!prev_prev_palm.empty())
            {
                // same as shifting the window that we see the palm through since hand estimator sees around the palm
                shiftPalm(palm, (palmCenter(palm) - palmCenter(prev_prev_palm)) * CROP_LEAD);
            }
            int64_t hand_duration{0};
            auto hand = [&] {
                RAIIClock clock{&hand_duration};
                return handEstimator.infer(ff, palm);
            }();
            info_vector_push(hand_inf_millis,static_cast<uint16_t>(hand_duration));

            if(hand)
            {
                hands.push_back(*hand);
                palms.push_back(palm);
                palm_circle_color = {100,255,0}; //green, indicates reused palm
            }
        }
        
        // if for some reason nothing was pushed at the previous step, find the palm first
        if(hands.empty())
        {
            int64_t palm_duration{0};
            {
                RAIIClock clock{&palm_duration};
                palms = palmDetector.infer(ff);
            }
            if(!palms.empty())
            {
                info_vector_push(palm_inf_millis, static_cast<uint16_t>(palm_duration));
            }

            for(const auto& palm : palms)
            {
                int64_t hand_duration{0};
                auto hand = [&] {
                    RAIIClock clock{&hand_duration};
                    return handEstimator.infer(ff, palm);
                }();
                info_vector_push(hand_inf_millis, static_cast<uint16_t>(hand_duration));
    
                if(hand)
                {
                    hands.push_back(*hand);
                }
            }
        }

        // unshifted palm of the real last result; empty if the hand was lost
        prev_prev_palm = prev_hand.empty() ? std::vector<float>{} : palmFromHand(prev_hand);
        if(!hands.empty())
        {
            prev_hand = hands[0];
        }
        else
        {
            prev_hand.clear();
        }

        // FPS of the whole loop (capture + detection + drawing), not just the models.
        auto now = std::chrono::steady_clock::now();
        float fps = 1.0f / std::chrono::duration<float>(now - lastFrameTime).count();
        lastFrameTime = now;

        cv::Mat vis = visualizeHands(ff, hands);
        displayFps(vis, fps);
        if(!hands.empty())
        {
            auto& hand = hands[0];

            // zoomInOnHand(hand, vis);

            controller.mouseUpdateFromHand(hand);
            drawPalmBounds(vis, getPalmBoundsNoThumb(hand));
            
            // draw a debug circle 
            cv::circle(vis, controller.getTrackingPoint(hand), 10, palm_circle_color, 
                        controller.is_active() ? cv::FILLED : cv::LINE_4);
        }
        else
        {
            controller.mouseUpdateNoHand();
        }
        
        cv::imshow("Live cam", vis);
        if(cv::waitKey(5) == ESC_KEY || cv::getWindowProperty("Live cam", cv::WND_PROP_VISIBLE) < 1)
        {
            spdlog::info("(ESC) Terminating..."); 
            break;
        }
    }

    // double init so the sum doesn't overflow uint16_t
    auto average = [](const std::vector<uint16_t>& v) {
        return v.empty() ? 0.0 : std::accumulate(v.begin(), v.end(), 0.0) / static_cast<double>(v.size());
    };

    spdlog::info("Avg palm inference: {:.2f} ms", average(palm_inf_millis));
    spdlog::info("Avg hand inference: {:.2f} ms", average(hand_inf_millis));

    return 0;
}

namespace camcursor
{

std::vector<float> palmFromHand(const std::vector<float>& hand)
{
    assert(hand.size() ==  HAND_VEC_SIZE && "palmFromHand: bad hand vector size");
    std::vector<float> palm(PALM_VEC_SIZE, 0.f);
    
    cv::Point2f tl{FLT_MAX, FLT_MAX}, br{-FLT_MAX, -FLT_MAX};
    // copy palm joint data from the hand and build the box around them
    for(size_t i = 0; i < MAX_PALM_JOINTS; ++i)
    {
        // calculate joint ids in the vector
        const auto i_hand = PALM_TO_HAND_JOINT_IDS[i];
        const auto to_j   = LANDMARKS_START + (i * PALM_LANDMARK_STRIDE);
        const auto from_j = LANDMARKS_START + (i_hand * HAND_LANDMARK_STRIDE);
        // copy x and y
        float x = palm[to_j] = hand[from_j];
        float y = palm[to_j + 1] = hand[from_j + 1];
        
        // find the min and max x and y for bounding box
        tl = {std::min(tl.x, x), std::min(tl.y, y)};
        br = {std::max(br.x, x), std::max(br.y, y)};
    }

    palm[BOX_X1] = tl.x;
    palm[BOX_Y1] = tl.y;
    palm[BOX_X2] = br.x; 
    palm[BOX_Y2] = br.y; 

    // copy the score from the hand
    palm[PALM_SCORE_IDX] = hand[HAND_SCORE_IDX];

    return palm;
}

cv::Point2f palmCenter(const std::vector<float>& palm)
{
    return {(palm[BOX_X1] + palm[BOX_X2]) / 2.f, (palm[BOX_Y1] + palm[BOX_Y2]) / 2.f};
}

// moves the palm box and all its landmarks by d
void shiftPalm(std::vector<float>& palm, cv::Point2f d)
{
    palm[BOX_X1] += d.x;
    palm[BOX_X2] += d.x;
    palm[BOX_Y1] += d.y;
    palm[BOX_Y2] += d.y;
    for(size_t i = 0; i < MAX_PALM_JOINTS; ++i)
    {
        palm[LANDMARKS_START + i * PALM_LANDMARK_STRIDE]     += d.x;
        palm[LANDMARKS_START + i * PALM_LANDMARK_STRIDE + 1] += d.y;
    }
}

} // namespace camcursor
