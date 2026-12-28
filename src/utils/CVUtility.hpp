#pragma once 
#include <opencv2/geometry.hpp>

namespace camcursor
{
constexpr bool pointInRect(const cv::Point3i& p, const cv::Rect& rect)
{
    return (rect.y < p.y && p.y < rect.y + rect.height
            && rect.x < p.x && p.x < rect.x + rect.width);
}

// k === multiplier by which to scale
inline cv::Rect scaleRect(cv::Rect r, float k)
{
    const int dx = cvRound(static_cast<float>(r.width)  * (k - 1.f) / 2.f);
    const int dy = cvRound(static_cast<float>(r.height) * (k - 1.f) / 2.f);
    return r - cv::Point(dx, dy) + cv::Size(2 * dx, 2 * dy);
}
}