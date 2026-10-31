#include "Controller.hpp"
#include "Utility.hpp"

void Controller::setState(const std::vector<float>& palm,
                          const std::vector<float>& handpose)
{
    auto palm_bounds  = getPalmBoundingBox(palm);
    auto thumb_top    = getHandJointCoords(handpose, THUMB_JOINT3);
    auto thumb_mid    = getHandJointCoords(handpose, THUMB_JOINT2);

    _active = point_in_bounds(thumb_top, palm_bounds) &&
              point_in_bounds(thumb_mid, palm_bounds);
}