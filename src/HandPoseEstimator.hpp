#pragma once

#include <opencv2/core.hpp>
#include <opencv2/dnn.hpp>

#include <optional>
#include <string>
#include <vector>

/**
 * Estimates 21 hand landmarks with the MediaPipe hand pose model (ONNX),
 * starting from a palm found by PalmDetector.
 * Adapted from the OpenCV Zoo handpose_estimation_mediapipe demo.
 *
 * Pipeline: preprocess (crop around the palm, rotate so fingers point up,
 * fit to 224x224 tensor) -> run network -> postprocess (undo crop and
 * rotation so landmarks are in original image pixels).
 *
 * Each result is 132 floats:
 *   [0..3]    hand box corners x1, y1, x2, y2 (image pixels)
 *   [4..66]   21 landmarks as x, y, z; x, y in image pixels,
 *             z is depth relative to the wrist (smaller = closer to camera)
 *   [67..129] same 21 landmarks in 3D metric coordinates (meters, origin at hand center)
 *   [130]     handedness, <= 0.5 left hand, > 0.5 right hand
 *   [131]     confidence score, 0..1
 *
 * Landmark order: 0 wrist, then 4 points per finger from base to tip:
 * 1-4 thumb, 5-8 index, 9-12 middle, 13-16 ring, 17-20 pinky.
 */
class HandPoseEstimator
{
public:
    /**
     * modelPath:     path to handpose_estimation_mediapipe_*.onnx
     * confThreshold: hands below this confidence are dropped
     */
    explicit HandPoseEstimator(const std::string& modelPath, float confThreshold = 0.9f);

    /**
     * Estimates the hand around one palm in a BGR image.
     * palm: one result of PalmDetector::infer for this image.
     * Returns the result (layout above), or nothing if confidence is too low.
     */
    std::optional<std::vector<float>> infer(const cv::Mat& image, const std::vector<float>& palm);

private:
    const float    c_conf_threshold;
    const cv::Size c_input_size; // the model only accepts 224x224 images

    cv::dnn::Net m_model;

    /** Everything postprocess needs to map landmarks back to the original image. */
    struct CropInfo
    {
        cv::Point2f rotated_box_tl; // final crop box in the rotated image
        cv::Point2f rotated_box_br;
        double angle;               // degrees the hand was rotated by
        cv::Mat rotation_matrix;    // 2x3, maps first crop -> rotated image
        cv::Point2f pad_bias;       // first crop's top-left in original image pixels
    };

    std::optional<std::pair<cv::Mat, CropInfo>> preprocess(const cv::Mat& image,
                                                           const std::vector<float>& palm);
    std::optional<std::vector<float>> postprocess(const std::vector<cv::Mat>& output_blobs,
                                                  const CropInfo& info);
};

/**
 * Returns a copy of image with hand boxes, handedness and skeletons drawn on it.
 * hands: HandPoseEstimator::infer results for this image.
 * fps:   drawn in the top-left corner when > 0.
 */
cv::Mat visualizeHands(const cv::Mat& image,
                       const std::vector<std::vector<float>>& hands,
                       bool print_results = false, float fps = 0.0f);
