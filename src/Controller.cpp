#include "Controller.hpp"
#include "Utility.hpp"

void Controller::setState(const std::vector<float>& palm,
                          const std::vector<float>& handpose)
{
    cv::Rect palm_bounds  = getPalmBoundingBox(palm);
    cv::Point3i thumb_tip = getHandJointCoords(handpose, THUMB_JOINT3);

    _active = point_in_bounds(thumb_tip, palm_bounds);
}