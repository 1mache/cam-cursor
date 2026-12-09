#include "HandTracker.hpp"
#include "Constants.hpp"
#include "RAIIClock.hpp"
#include "Visualization.hpp"
#include "OutputTranslation.hpp"

#include <cassert>
#include <numeric>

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

std::optional<std::vector<float>> HandTracker::recordHand()
{
#ifdef CAM_CURSOR_DEV_MODE
    auto lastFrameTime = std::chrono::steady_clock::now();
#endif

    cv::Mat frame;

    capture.read(frame);
    assertFatal(!frame.empty(), "Blank frame read from camera");
    
    // Mirror so moving your hand right moves it right on screen.
    // Detect on the mirrored frame so drawn results line up with it.
    cv::Mat ff;
    cv::flip(frame, ff, 1);
    
    // Two stages: find palms, then estimate the full hand around each one.
    std::optional<std::vector<float>> hand{};    
    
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
        // gonna be empty if confidence is not enough
#ifdef CAM_CURSOR_DEV_MODE
        int64_t hand_duration{0};
        hand = [&] {
            RAIIClock clock{&hand_duration};
            return hand_estimator.infer(ff, palm);
        }();
        if(hand) infoVectorPush(hand_inf_millis, hand_inf_access_count, static_cast<uint16_t>(hand_duration));
#else
        hand = hand_estimator.infer(ff, palm);
#endif
    }
    
    // if for some reason nothing was pushed at the previous step, find the palm first
    if(!hand)
    {
        std::vector<std::vector<float>> palms;
#ifdef CAM_CURSOR_DEV_MODE
        int64_t palm_duration{0};
        {
            RAIIClock clock{&palm_duration};
            palms = palm_detector.infer(ff);
        }
#else
        palms = palm_detector.infer(ff);
#endif

        if(!palms.empty())
        {
#ifdef CAM_CURSOR_DEV_MODE
            infoVectorPush(palm_inf_millis, palm_inf_access_count, static_cast<uint16_t>(palm_duration));

            int64_t hand_duration{0};
            hand = [&] {
                RAIIClock clock{&hand_duration};
                return hand_estimator.infer(ff, palms[0]);
            }();
            if(hand) infoVectorPush(hand_inf_millis, hand_inf_access_count, static_cast<uint16_t>(hand_duration));
#else
            hand = hand_estimator.infer(ff, palms[0]);
#endif
        }
    }

    // unshifted palm of the real last result; empty if the hand was lost
    prev_prev_palm = prev_hand.empty() ? std::vector<float>{} : palmFromHand(prev_hand);
    if(hand)
    {
        prev_hand = *hand;
    }
    else
    {
        prev_hand.clear();
    }

#ifdef CAM_CURSOR_DEV_MODE
    // FPS of the whole loop (capture + detection + drawing), not just the models.
    auto now = std::chrono::steady_clock::now();
    float fps = 1.0f / std::chrono::duration<float>(now - lastFrameTime).count();
    lastFrameTime = now;

    cv::Mat vis = ff;
    if(hand)
    {
        vis = visualizeHands(ff, {*hand});
        drawPalmBounds(vis, getPalmBoundsNoThumb(*hand));
        displayFps(vis, fps);
    }

    m_last_frame_vis = vis;
#endif

    return hand;
}

#ifdef CAM_CURSOR_DEV_MODE

void HandTracker::logInferenceStats()
{
    // double init so the sum doesn't overflow uint16_t
    auto average = [](const std::vector<uint16_t>& v) {
        return v.empty() ? 0.0 : std::accumulate(v.begin(), v.end(), 0.0) / static_cast<double>(v.size());
    };

    spdlog::info("Avg palm inference: {:.2f} ms", average(palm_inf_millis));
    spdlog::info("Avg hand inference: {:.2f} ms", average(hand_inf_millis));
}

cv::Mat HandTracker::getVisulizationFrame()
{
    return m_last_frame_vis;
}
#endif // CAM_CURSOR_DEV_MODE

} // namespace camcursor