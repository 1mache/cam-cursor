#pragma once
#include <cassert>
#include <cstddef>
#include <opencv2/geometry.hpp>

#include <concepts>

template <std::integral T>
constexpr size_t to_sizeT(T intgr)
{
    assert(intgr >= 0 && "Trying to cast negative size");
    return static_cast<size_t>(intgr);
};

constexpr bool point_in_bounds(const cv::Point3i& p, const cv::Rect& rect)
{
    return (rect.y < p.y && p.y < rect.y + rect.height
            && rect.x < p.x && p.x < rect.x + rect.width);
}