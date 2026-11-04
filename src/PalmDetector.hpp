#pragma once

#include <opencv2/core.hpp>
#include <opencv2/dnn.hpp>

#include <string>
#include <vector>

/**
 * Finds palms in an image with the MediaPipe palm detection model (ONNX).
 * Adapted from the OpenCV Zoo palm_detection_mediapipe demo.
 *
 * Pipeline: preprocess (fit image to 192x192 tensor) -> run network ->
 * postprocess (turn 2016 raw guesses into a few palm boxes).
 *
 * Each result is 19 floats, in original image pixels:
 *   [0..3]   box corners x1, y1, x2, y2
 *   [4..17]  7 palm landmarks as x, y pairs (wrist, finger bases)
 *   [18]     confidence score, 0..1
 */
class PalmDetector
{
public:
    /**
     * modelPath:      path to palm_detection_mediapipe_*.onnx
     * nmsThreshold:   boxes overlapping a better box by more than this IoU are dropped
     * scoreThreshold: guesses below this confidence are dropped
     */
    explicit PalmDetector(const std::string& modelPath,
                          float nmsThreshold   = 0.3f,
                          float scoreThreshold = 0.5f);

    /** Detects palms in a BGR image of any size. Returns one result per palm (layout above). */
    std::vector<std::vector<float>> infer(const cv::Mat& image);

private:
    const float                    c_nms_threshold;
    const float                    c_score_threshold;
    const cv::Size                 c_input_size; // the model only accepts 192x192 images
    const std::vector<cv::Point2f> c_anchors;

    cv::dnn::Net m_model;

    static std::vector<cv::Point2f> loadAnchors();

    std::pair<cv::Mat, cv::Point2f> preprocess(const cv::Mat& image);
    std::vector<std::vector<float>> postprocess(const std::vector<cv::Mat>& output_blobs,
                                                const cv::Size& original_size,
                                                const cv::Point2f& pad_bias);
};

/**
 * Returns a copy of image with palm boxes, scores and landmarks drawn on it.
 * results: output of PalmDetector::infer for this image.
 * fps:     drawn in the top-left corner when > 0.
 */
cv::Mat visualizePalms(const cv::Mat& image,
                  const std::vector<std::vector<float>>& results,
                  bool print_results = false, float fps = 0.0f);
