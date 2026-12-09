#pragma once
// dev mode only: compiled out otherwise
#ifdef CAM_CURSOR_DEV_MODE
#include <opencv2/core.hpp>
#include <vector>

namespace camcursor
{

/**
 * Returns a copy of image with palm boxes, scores and landmarks drawn on it.
 * results: output of PalmDetector::infer for this image.
 * fps:     drawn in the top-left corner when > 0.
 */
cv::Mat visualizePalms(const cv::Mat& image,
                       const std::vector<std::vector<float>>& results,
                       float fps = 0.0f);

/**
 * Returns a copy of image with hand boxes, handedness and skeletons drawn on it.
 * hands: HandPoseEstimator::infer results for this image.
 */
cv::Mat visualizeHands(const cv::Mat& image,
                       const std::vector<std::vector<float>>& hands);

/**
 * Draws fps onto vis in the top-left corner.
 */
void displayFps(cv::Mat& vis, float fps);

/**
 * Draws palm_bounds onto vis
 */
void drawPalmBounds(cv::Mat& vis, cv::Rect palm_bounds);

void zoomInOnHand(std::vector<float>& hand, cv::Mat& vis);

} // namespace camcursor
#endif // CAM_CURSOR_DEV_MODE
