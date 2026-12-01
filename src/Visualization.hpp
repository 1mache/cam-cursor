#pragma once
#include <opencv2/core.hpp>
#include <vector>

/**
 * Returns a copy of image with palm boxes, scores and landmarks drawn on it.
 * results: output of PalmDetector::infer for this image.
 * fps:     drawn in the top-left corner when > 0.
 */
cv::Mat visualizePalms(const cv::Mat& image,
                  const std::vector<std::vector<float>>& results,
                  bool print_results = false, float fps = 0.0f);

/**
 * Returns a copy of image with hand boxes, handedness and skeletons drawn on it.
 * hands: HandPoseEstimator::infer results for this image.
 * fps:   drawn in the top-left corner when > 0.
 */
cv::Mat visualizeHands(const cv::Mat& image,
                       const std::vector<std::vector<float>>& hands,
                       bool print_results = false, float fps = 0.0f);

/**
 * Draws palm_bounds onto vis, plus the thumb joints tested for activation:
 * green = inside the bounds, red = outside.
 */
void drawPalmBounds(cv::Mat& vis, const cv::Rect& palm_bounds, const std::vector<float>& hand);

/**
 * Returns a copy of image with hand boxes, handedness and skeletons drawn on it.
 * hands: HandPoseEstimator::infer results for this image.
 * fps:   drawn in the top-left corner when > 0.
 */
void zoomInOnHand(std::vector<float>& hand, const cv::Mat& frame);