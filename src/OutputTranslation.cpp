#include "OutputTranslation.hpp"
#include "Utility.hpp"
#include <cassert>

cv::Rect getPalmBoundingBox(const std::vector<float>& palm)
{
    assert(palm.size() == PALM_VEC_SIZE && "Invalid input for function");
    cv::Point tl(static_cast<int>(palm[0]), static_cast<int>(palm[1]));
    cv::Point br(static_cast<int>(palm[2]), static_cast<int>(palm[3])); 
    return cv::Rect(tl, br);
}

cv::Rect getHandBoundingBox(const std::vector<float>& hand)
{
    assert(hand.size() == HAND_VEC_SIZE && "Invalid input for function");
    cv::Point tl(static_cast<int>(hand[0]), static_cast<int>(hand[1]));
    cv::Point br(static_cast<int>(hand[2]), static_cast<int>(hand[3]));
    return cv::Rect(tl, br);
}

cv::Point2f getPalmJointCoords(const std::vector<float>& palm, int joint_id)
{
    assert(joint_id >= 0 && palm.size() == PALM_VEC_SIZE && "Invalid input for function");
    return cv::Point2f{
        palm[sizecast(4 + 2*joint_id)], 
        palm[sizecast(4 + 2*joint_id + 1)]
    };
}

cv::Point3f getHandJointCoords(const std::vector<float>& hand, int joint_id)
{
    assert(joint_id >= 0 && hand.size() == HAND_VEC_SIZE && "Invalid input for function");
    return cv::Point3f{
        hand[sizecast(4 + 3*joint_id)], 
        hand[sizecast(4 + 3*joint_id + 1)],
        hand[sizecast(4 + 3*joint_id + 2)]
    };
}
