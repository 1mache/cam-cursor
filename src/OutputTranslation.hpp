#pragma once
#include <opencv2/core.hpp>
#include <vector>

inline constexpr int    MAX_PALM_JOINTS = 7;  
inline constexpr int    MAX_HAND_JOINTS = 21;  
inline constexpr size_t PALM_VEC_SIZE   = 19;  
inline constexpr size_t HAND_VEC_SIZE   = 132;  

cv::Rect    getPalmBoundingBox(const std::vector<float>& palm);
cv::Rect    getHandBoundingBox(const std::vector<float>& hand);

// gets the x and y coordinates of palm joint in terms of screen
cv::Point2f getPalmJointCoords(const std::vector<float>& palm, int joint_id);
// gets the (x,y,z) coordinates of hand joint in terms of screen
cv::Point3f getHandJointCoords(const std::vector<float>& hand, int joint_id);
