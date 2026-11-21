#include "HandPoseEstimator.hpp"
#include "Constants.hpp"

#include <opencv2/geometry.hpp> // getRotationMatrix2D, invertAffineTransform (moved here in OpenCV 5)
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cfloat>
#include <cmath>
#include <iostream>
#include <utility>

namespace
{
// The palm box only covers the palm; these grow it to cover the whole hand.
// Shifts are fractions of box width/height (negative y = towards the fingers).
constexpr float PALM_BOX_PRE_ENLARGE_FACTOR = 4.0f;
const cv::Point2f PALM_BOX_SHIFT_VECTOR(0.0f, -0.4f);
constexpr float PALM_BOX_ENLARGE_FACTOR = 3.0f;
const cv::Point2f HAND_BOX_SHIFT_VECTOR(0.0f, -0.1f);
constexpr float HAND_BOX_ENLARGE_FACTOR = 1.65f;

struct Crop
{
    cv::Mat image;   // square, black padded; empty if box fell outside the image
    cv::Point2i tl;  // crop box in source image pixels, clamped to the image
    cv::Point2i br;
    cv::Point2i bias; // source position of the padded image's top-left corner
};

/**
 * Cuts a square region around a box out of image.
 *
 * The box (tl, br) is first moved by shift (fraction of its size), then
 * scaled by enlarge around its center, then clamped to the image. The cut
 * is padded with black to a square so the hand is not stretched later.
 *
 * pad_to_diagonal: pad to the cut's diagonal instead of its longer side,
 *                  so rotating the result does not push corners off-image.
 */
Crop cropAndPad(const cv::Mat& image, cv::Point2f tl, cv::Point2f br,
                cv::Point2f shift, float enlarge, bool pad_to_diagonal)
{
    cv::Point2f wh = br - tl;
    cv::Point2f offset(shift.x * wh.x, shift.y * wh.y);
    tl += offset;
    br += offset;

    cv::Point2f center = (tl + br) * 0.5f;
    cv::Point2f half_size = (br - tl) * (enlarge / 2.0f);

    Crop crop;
    crop.tl = cv::Point2i(std::clamp(static_cast<int>(center.x - half_size.x), 0, image.cols),
                          std::clamp(static_cast<int>(center.y - half_size.y), 0, image.rows));
    crop.br = cv::Point2i(std::clamp(static_cast<int>(center.x + half_size.x), 0, image.cols),
                          std::clamp(static_cast<int>(center.y + half_size.y), 0, image.rows));
    if (crop.br.x <= crop.tl.x || crop.br.y <= crop.tl.y)
    {
        return crop;
    }

    cv::Mat cut = image(cv::Rect(crop.tl, crop.br));
    int side = pad_to_diagonal ? static_cast<int>(std::hypot(cut.cols, cut.rows))
                               : std::max(cut.cols, cut.rows);
    int pad_w = side - cut.cols;
    int pad_h = side - cut.rows;
    int left = pad_w / 2;
    int top = pad_h / 2;
    cv::copyMakeBorder(cut, crop.image, top, pad_h - top, left, pad_w - left,
                       cv::BORDER_CONSTANT, cv::Scalar(0, 0, 0));
    crop.bias = crop.tl - cv::Point2i(left, top);
    return crop;
}

} // namespace

HandPoseEstimator::HandPoseEstimator(const std::string& modelPath, float confThreshold)
    : c_conf_threshold(confThreshold),
      c_input_size(224, 224)
{
    m_model = cv::dnn::readNet(modelPath);
}

std::optional<std::vector<float>> HandPoseEstimator::infer(const cv::Mat& image,
                                                           const std::vector<float>& palm)
{
    auto prepared = preprocess(image, palm);
    if (!prepared)
    {
        return std::nullopt;
    }
    auto& [blob, info] = *prepared;
    m_model.setInput(blob);
    std::vector<cv::Mat> outputs;
    m_model.forward(outputs, m_model.getUnconnectedOutLayersNames());
    return postprocess(outputs, info);
}

/**
 * Turns the area around a palm into the tensor the model expects:
 * 1x224x224x3 floats, RGB, values 0..1, hand upright (fingers pointing up).
 *
 * Two crops: a generous one around the palm so rotating it loses nothing,
 * then, after rotating, a tighter one around the now-upright hand.
 *
 * Returns nothing if the palm box lies outside the image.
 */
std::optional<std::pair<cv::Mat, HandPoseEstimator::CropInfo>>
HandPoseEstimator::preprocess(const cv::Mat& image, const std::vector<float>& palm)
{
    assert(palm.size() == PALM_VEC_SIZE && "preprocess: bad palm vector size");
    Crop first = cropAndPad(image, {palm[BOX_X1], palm[BOX_Y1]}, {palm[BOX_X2], palm[BOX_Y2]},
                            {0.0f, 0.0f}, PALM_BOX_PRE_ENLARGE_FACTOR, true);
    if (first.image.empty())
    {
        return std::nullopt;
    }

    CropInfo info;
    info.pad_bias = cv::Point2f(first.bias);

    // From here on, coordinates are relative to the first crop.
    cv::Point2f center = (cv::Point2f(first.tl) + cv::Point2f(first.br)) * 0.5f - info.pad_bias;
    std::vector<cv::Point2f> palm_landmarks;
    for (size_t j = 0; j < MAX_PALM_JOINTS; j++)
    {
        const size_t base = LANDMARKS_START + j * PALM_LANDMARK_STRIDE;
        palm_landmarks.emplace_back(palm[base] - info.pad_bias.x,
                                    palm[base + 1] - info.pad_bias.y);
    }

    // Angle that turns the wrist -> middle finger base direction straight up,
    // wrapped to [-180, 180) degrees.
    // (direct access here because the precious loop threw away the bounding box)
    cv::Point2f p1 = palm_landmarks[PALM_BASE];
    cv::Point2f p2 = palm_landmarks[MIDDLE_FINGER_BASE];
    double radians = CV_PI / 2 - std::atan2(static_cast<double>(p1.y - p2.y),
                                            static_cast<double>(p2.x - p1.x));
    radians -= 2 * CV_PI * std::floor((radians + CV_PI) / (2 * CV_PI));
    info.angle = radians * 180.0 / CV_PI;

    info.rotation_matrix = cv::getRotationMatrix2D(center, info.angle, 1.0);
    cv::Mat rotated_image;
    cv::warpAffine(first.image, rotated_image, info.rotation_matrix, first.image.size());

    // Tight box around the rotated palm landmarks, then grow it to the whole hand.
    std::vector<cv::Point2f> rotated_landmarks;
    cv::transform(palm_landmarks, rotated_landmarks, info.rotation_matrix);
    cv::Point2f lo = rotated_landmarks[0];
    cv::Point2f hi = rotated_landmarks[0];
    for (const auto& p : rotated_landmarks)
    {
        lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)};
        hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)};
    }
    Crop second = cropAndPad(rotated_image, lo, hi, PALM_BOX_SHIFT_VECTOR,
                             PALM_BOX_ENLARGE_FACTOR, false);
    if (second.image.empty())
    {
        return std::nullopt;
    }
    info.rotated_box_tl = cv::Point2f(second.tl);
    info.rotated_box_br = cv::Point2f(second.br);

    cv::Mat resized;
    cv::resize(second.image, resized, c_input_size, 0, 0, cv::INTER_AREA);

    cv::dnn::Image2BlobParams params;
    params.datalayout = cv::DATA_LAYOUT_NHWC; // TensorFlow order: batch, height, width, channels
    params.ddepth = CV_32F;
    params.mean = cv::Scalar::all(0);
    params.scalefactor = cv::Scalar::all(1.0 / 255.0); // 0..255 -> 0..1
    params.size = c_input_size;
    params.swapRB = true; // OpenCV images are BGR, the model wants RGB
    params.paddingmode = cv::dnn::DNN_PMODE_NULL; // already square

    return std::make_pair(cv::dnn::blobFromImageWithParams(resized, params), info);
}

/**
 * Turns raw network output into one hand result.
 *
 * output_blobs: [0] landmarks (21 x/y/z in 224x224 crop pixels), [1] confidence,
 *               [2] handedness, [3] world landmarks (21 x/y/z in meters)
 * info:         crop and rotation from preprocess, undone here
 *
 * Returns the result (layout in HandPoseEstimator.hpp), or nothing if
 * confidence is below the threshold.
 */
std::optional<std::vector<float>> HandPoseEstimator::postprocess(
    const std::vector<cv::Mat>& output_blobs, const CropInfo& info)
{
    const float* landmarks = output_blobs[0].ptr<float>();
    float conf = output_blobs[1].ptr<float>()[0];
    float handedness = output_blobs[2].ptr<float>()[0];
    const float* world_landmarks = output_blobs[3].ptr<float>();

    if (conf < c_conf_threshold)
    {
        return std::nullopt;
    }

    // Crop was squared before resizing, so one scale fits both axes.
    cv::Point2f crop_size = info.rotated_box_br - info.rotated_box_tl;
    float scale = std::max(crop_size.x / static_cast<float>(c_input_size.width),
                           crop_size.y / static_cast<float>(c_input_size.height));

    // Turns a point back by the angle preprocess rotated the hand upright.
    cv::Mat coords_rotation = cv::getRotationMatrix2D(cv::Point2f(0, 0), info.angle, 1.0);
    const auto r00 = static_cast<float>(coords_rotation.at<double>(0, 0));
    const auto r01 = static_cast<float>(coords_rotation.at<double>(0, 1));
    const auto r10 = static_cast<float>(coords_rotation.at<double>(1, 0));
    const auto r11 = static_cast<float>(coords_rotation.at<double>(1, 1));
    auto rotate = [&](float x, float y)
    {
        return cv::Point2f(x * r00 + y * r10, x * r01 + y * r11);
    };

    // Landmarks are measured from the crop center, so find where that center
    // sits in the original image: undo the rotation, then the first crop.
    cv::Mat inverse;
    cv::invertAffineTransform(info.rotation_matrix, inverse);
    // transform takes in vectors so we create vectors of 1 element
    std::vector<cv::Point2f> v_center{((info.rotated_box_tl + info.rotated_box_br) * 0.5)}, v_back;
    cv::transform(v_center, v_back, inverse);
    cv::Point2f origin = v_back[0] + info.pad_bias;

    // box + screen landmarks + world landmarks + handedness + confidence
    std::vector<float> result(HAND_VEC_SIZE);
    float* screen = result.data() + LANDMARKS_START;
    float* world = screen + MAX_HAND_JOINTS * HAND_LANDMARK_STRIDE;
    const float half_w = static_cast<float>(c_input_size.width) / 2;
    const float half_h = static_cast<float>(c_input_size.height) / 2;

    cv::Point2f lo(FLT_MAX, FLT_MAX);
    cv::Point2f hi(-FLT_MAX, -FLT_MAX);
    for (size_t i = 0; i < MAX_HAND_JOINTS * HAND_LANDMARK_STRIDE; i += HAND_LANDMARK_STRIDE)
    {
        // Crop pixels, centered on the crop -> rotate back -> image pixels.
        cv::Point2f p = rotate((landmarks[i] - half_w) * scale,
                               (landmarks[i + 1] - half_h) * scale) + origin;
        screen[i] = p.x;
        screen[i + 1] = p.y;
        screen[i + 2] = landmarks[i + 2] * scale;
        lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)};
        hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)};

        cv::Point2f w = rotate(world_landmarks[i], world_landmarks[i + 1]);
        world[i] = w.x;
        world[i + 1] = w.y;
        world[i + 2] = world_landmarks[i + 2];
    }

    // Box around all landmarks, nudged towards the fingers and grown so the
    // fingertips are not on its edge.
    cv::Point2f wh = hi - lo;
    cv::Point2f center = (lo + hi) * 0.5f + cv::Point2f(HAND_BOX_SHIFT_VECTOR.x * wh.x,
                                                        HAND_BOX_SHIFT_VECTOR.y * wh.y);
    cv::Point2f half_size = wh * (HAND_BOX_ENLARGE_FACTOR / 2.0f);
    result[BOX_X1] = center.x - half_size.x;
    result[BOX_Y1] = center.y - half_size.y;
    result[BOX_X2] = center.x + half_size.x;
    result[BOX_Y2] = center.y + half_size.y;

    result[HAND_HANDEDNESS_IDX] = handedness;
    result[HAND_SCORE_IDX] = conf;
    return result;
}

cv::Mat visualizeHands(const cv::Mat& image,
                       const std::vector<std::vector<float>>& hands,
                       bool print_results, float fps)
{
    // Bones as landmark index pairs: wrist to each finger base, then along each finger.
    static constexpr std::array<std::pair<size_t, size_t>, 20> BONES = {{
        {0, 1}, {1, 2}, {2, 3}, {3, 4},
        {0, 5}, {5, 6}, {6, 7}, {7, 8},
        {0, 9}, {9, 10}, {10, 11}, {11, 12},
        {0, 13}, {13, 14}, {14, 15}, {15, 16},
        {0, 17}, {17, 18}, {18, 19}, {19, 20},
    }};

    cv::Mat output = image.clone();

    if (fps > 0)
    {
        cv::putText(output, cv::format("FPS: %.2f", static_cast<double>(fps)), cv::Point(0, 15),
                    cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 0, 255));
    }

    for (size_t i = 0; i < hands.size(); i++)
    {
        const std::vector<float>& hand = hands[i];
        assert(hand.size() == HAND_VEC_SIZE && "visualizeHands: bad hand vector size");
        const float* screen = hand.data() + LANDMARKS_START;
        const char* handedness = hand[HAND_HANDEDNESS_IDX] <= 0.5f ? "Left" : "Right";
        cv::Point tl(static_cast<int>(hand[BOX_X1]), static_cast<int>(hand[BOX_Y1]));
        cv::Point br(static_cast<int>(hand[BOX_X2]), static_cast<int>(hand[BOX_Y2]));

        auto point = [&](size_t j)
        {
            return cv::Point(static_cast<int>(screen[j * HAND_LANDMARK_STRIDE]),
                             static_cast<int>(screen[j * HAND_LANDMARK_STRIDE + 1]));
        };

        cv::rectangle(output, tl, br, cv::Scalar(0, 255, 0), 2);
        cv::putText(output, handedness, tl + cv::Point(0, 12),
                    cv::FONT_HERSHEY_DUPLEX, 0.5, cv::Scalar(0, 0, 255));

        for (const auto& [a, b] : BONES)
        {
            cv::line(output, point(a), point(b), cv::Scalar(255, 255, 255), 2);
        }

        // Closer joints (more negative z) get bigger dots.
        for (size_t j = 0; j < MAX_HAND_JOINTS; j++)
        {
            int radius = std::clamp(5 - static_cast<int>(std::floor(screen[j * HAND_LANDMARK_STRIDE + 2] / 5.0f)), 0, 14);
            cv::circle(output, point(j), radius, cv::Scalar(0, 0, 255), -1);
        }

        if (print_results)
        {
            std::cout << "-----------hand " << i + 1 << "-----------\n";
            std::cout << "conf: " << hand[HAND_SCORE_IDX] << "\n";
            std::cout << "handedness: " << handedness << "\n";
            std::cout << "hand box: [" << hand[BOX_X1] << ", " << hand[BOX_Y1] << ", "
                      << hand[BOX_X2] << ", " << hand[BOX_Y2] << "]\n";
            std::cout << "hand landmarks:\n";
            for (size_t j = 0; j < MAX_HAND_JOINTS; j++)
            {
                std::cout << "\t(" << screen[j * HAND_LANDMARK_STRIDE] << ", "
                          << screen[j * HAND_LANDMARK_STRIDE + 1]
                          << ", " << screen[j * HAND_LANDMARK_STRIDE + 2] << ")\n";
            }
        }
    }

    return output;
}
