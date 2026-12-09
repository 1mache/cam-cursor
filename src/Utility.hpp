#pragma once
#include <cassert>
#include <opencv2/geometry.hpp>

#include <concepts>
#include <cstdlib>
#include <string>
#include <windows.h>
#include <spdlog/spdlog.h>

namespace camcursor
{

/** @brief Logs @p message, shows a message box, and terminates immediately. Active in release too. */
[[noreturn]] inline void fatalError(const std::string& message)
{
    spdlog::critical("Fatal error {} terminating", message);
    MessageBoxA(nullptr, message.c_str(), "Fatal Error", MB_ICONERROR | MB_OK);
    std::exit(EXIT_FAILURE);
}

/** @brief Release-build assert: calls fatalError(@p message) when @p ok is false. */
inline void assertFatal(bool ok, const std::string& message)
{
    if (!ok) fatalError(message);
}

template <std::integral T>
constexpr size_t toSizeT(T intgr)
{
    assert(intgr >= 0 && "Trying to cast negative size");
    return static_cast<size_t>(intgr);
};

constexpr bool pointInRect(const cv::Point3i& p, const cv::Rect& rect)
{
    return (rect.y < p.y && p.y < rect.y + rect.height
            && rect.x < p.x && p.x < rect.x + rect.width);
}

// k === multiplier by which to scale
inline cv::Rect scale_rect(cv::Rect r, float k)
{
    const int dx = cvRound(static_cast<float>(r.width)  * (k - 1.f) / 2.f);
    const int dy = cvRound(static_cast<float>(r.height) * (k - 1.f) / 2.f);
    return r - cv::Point(dx, dy) + cv::Size(2 * dx, 2 * dy);
}

} // namespace camcursor
