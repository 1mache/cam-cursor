#pragma once
#include <opencv2/core.hpp>
#include <vector>
#include "Constants.hpp"

namespace camcursor
{

cv::Rect    getPalmBoundingBox(const std::vector<float>& palm);
// palm box from current-frame wrist + knuckles only. thumb joints must not shape
// the box they're tested against, or they sit on its edge and flicker
cv::Rect    getPalmBoundsNoThumb(const std::vector<float>& hand);
cv::Rect    getHandBoundingBox(const std::vector<float>& hand);

// gets the x and y coordinates of palm joint in terms of screen
cv::Point2f getPalmJointCoords(const std::vector<float>& palm, int joint_id);
// gets the (x,y,z) coordinates of hand joint in terms of screen
cv::Point3f getHandJointCoords(const std::vector<float>& hand, int joint_id);

} // namespace camcursor
