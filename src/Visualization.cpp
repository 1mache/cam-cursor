#include "Visualization.hpp"
#include "Constants.hpp"
#include "OutputTranslation.hpp"
#include "Utility.hpp"
#include <opencv2/imgproc.hpp>
#include <iostream>

void drawPalmBounds(cv::Mat& vis, const cv::Rect& palm_bounds, const std::vector<float>& hand)
{
    cv::rectangle(vis, palm_bounds, cv::Scalar(255, 255, 0), 1);
    for (int j : {THUMB_JOINT2, THUMB_JOINT3})
    {
        auto p = getHandJointCoords(hand, j);
        bool inside = point_in_bounds(p, palm_bounds);
        cv::circle(vis, cv::Point(static_cast<int>(p.x), static_cast<int>(p.y)), 4,
                   inside ? cv::Scalar(0, 255, 0) : cv::Scalar(0, 0, 255), cv::FILLED);
    }
}


cv::Mat visualizePalms(const cv::Mat& image,
                  const std::vector<std::vector<float>>& results,
                  bool print_results, float fps) 
{
    cv::Mat output = image.clone();

    if (fps > 0) 
    {
        cv::putText(output, cv::format("FPS: %.2f", static_cast<double>(fps)), cv::Point(0, 15),
                    cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 0, 255));
    }

    for (size_t i = 0; i < results.size(); i++) 
    {
        const std::vector<float>& result = results[i];
        assert(result.size() == PALM_VEC_SIZE && "visualizePalms: bad palm vector size");
        float score = result[PALM_SCORE_IDX];

        cv::rectangle(
            output,
            cv::Point(static_cast<int>(result[BOX_X1]), static_cast<int>(result[BOX_Y1])),
            cv::Point(static_cast<int>(result[BOX_X2]), static_cast<int>(result[BOX_Y2])),
            cv::Scalar(0, 255, 0), 2);

        // Score just inside the box's top-left corner.
        cv::putText(output, cv::format("%.4f", static_cast<double>(score)),
                    cv::Point(static_cast<int>(result[BOX_X1]),
                              static_cast<int>(result[BOX_Y1]) + 12),
                    cv::FONT_HERSHEY_DUPLEX, 0.5, cv::Scalar(0, 255, 0));

        for (size_t j = 0; j < MAX_PALM_JOINTS; j++)
        {
            const size_t base = LANDMARKS_START + j * PALM_LANDMARK_STRIDE;
            cv::Point point(static_cast<int>(result[base]),
                            static_cast<int>(result[base + 1]));
            cv::circle(output, point, 2, cv::Scalar(0, 0, 255), 2);
        }

        if (print_results) 
        {
            std::cout << "-----------palm " << i + 1 << "-----------\n";
            std::cout << "score: " << score << "\n";
            std::cout << "palm box: [" << result[BOX_X1] << ", " << result[BOX_Y1] << ", "
                      << result[BOX_X2] << ", " << result[BOX_Y2] << "]\n";
            std::cout << "palm landmarks:\n";
            for (size_t j = 0; j < MAX_PALM_JOINTS; j++)
            {
                const size_t base = LANDMARKS_START + j * PALM_LANDMARK_STRIDE;
                std::cout << "\t(" << result[base] << ", "
                          << result[base + 1] << ")\n";
            }
        }
    }

    return output;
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

void zoomInOnHand(std::vector<float>& hand, cv::Mat& vis)
{
    static constexpr int PIC_IN_PIC_DIMS = 160;

    assert(hand.size() == HAND_VEC_SIZE && "zoomInOnHand: bad hand vector size");
    auto x = hand[BOX_X1], y = hand[BOX_Y1], w = hand[BOX_X2] - x, h = hand[BOX_Y2] - y;
    cv::Rect2f hand_rect{x, y, w, h};
    // trim to window rect (model can guess out of bounds)
    hand_rect &= {0, 0, float(vis.cols), float(vis.rows)};
    // roi - region of interest
    cv::Mat hand_roi = vis(cv::Rect(hand_rect));
    if (!hand_roi.empty())
    {
        cv::Mat show_roi{};
        // resize to picture in picture size
        auto dim = PIC_IN_PIC_DIMS;
        cv::resize(hand_roi, show_roi, cv::Size(dim, dim));
        show_roi.copyTo(vis(cv::Rect{vis.cols - dim, 0, dim, dim}));
    }
}