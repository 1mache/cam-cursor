#include "OutputTranslation.hpp"
#include "utils/CVUtility.hpp"
#include "utils/Utility.hpp"
#include <cassert>

namespace camcursor
{

cv::Rect getPalmBoundingBox(const std::vector<float>& palm)
{
    assert(palm.size() == PALM_VEC_SIZE && "Invalid input for function");
    cv::Point tl(static_cast<int>(palm[BOX_X1]), static_cast<int>(palm[BOX_Y1]));
    cv::Point br(static_cast<int>(palm[BOX_X2]), static_cast<int>(palm[BOX_Y2]));
    return cv::Rect(tl, br);
}

cv::Rect getPalmBoundsNoThumb(const std::vector<float>& hand)
{
    std::vector<cv::Point2f> pts;
    for(int j : {WRIST, INDEX_BASE, MIDDL_BASE, RING_BASE, PINKY_BASE})
    {
        auto p = getHandJointCoords(hand, j);
        pts.emplace_back(p.x, p.y);
    }
    return scaleRect(cv::boundingRect(pts),1.25f);
}

cv::Rect getHandBoundingBox(const std::vector<float>& hand)
{
    assert(hand.size() == HAND_VEC_SIZE && "Invalid input for function");
    cv::Point tl(static_cast<int>(hand[BOX_X1]), static_cast<int>(hand[BOX_Y1]));
    cv::Point br(static_cast<int>(hand[BOX_X2]), static_cast<int>(hand[BOX_Y2]));
    return cv::Rect(tl, br);
}

cv::Point2f getPalmJointCoords(const std::vector<float>& palm, int joint_id)
{
    assert(joint_id >= 0 && toSizeT(joint_id) < MAX_PALM_JOINTS
           && palm.size() == PALM_VEC_SIZE && "Invalid input for function");
    const size_t base = LANDMARKS_START + toSizeT(joint_id) * PALM_LANDMARK_STRIDE;
    return cv::Point2f{palm[base], palm[base + 1]};
}

cv::Point3f getHandJointCoords(const std::vector<float>& hand, int joint_id)
{
    assert(joint_id >= 0 && toSizeT(joint_id) < MAX_HAND_JOINTS
           && hand.size() == HAND_VEC_SIZE && "Invalid input for function");
    const size_t base = LANDMARKS_START + toSizeT(joint_id) * HAND_LANDMARK_STRIDE;
    return cv::Point3f{hand[base], hand[base + 1], hand[base + 2]};
}

} // namespace camcursor
