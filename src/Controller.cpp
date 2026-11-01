#include "Controller.hpp"
#include "Utility.hpp"
#include <windows.h>

namespace
{
static constexpr int SCREEN_W = 1920;
static constexpr int SCREEN_H = 1080;

bool sendCursorTo(int x_px, int y_px)
{
    constexpr LONG norm     = 65536LL;
    constexpr LONG halfnorm = norm/2;

    const int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    INPUT in{};
    in.type       = INPUT_MOUSE;
    // calculate normalized coordinates. + 0.5f for pixel allignment. 0.5f * norm = halfnorm
    in.mi.dx      = static_cast<LONG>((norm * (x_px - vx) + halfnorm) / vw);
    in.mi.dy      = static_cast<LONG>((norm * (y_px - vy) + halfnorm) / vh);
    in.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;

    return SendInput(1, &in, sizeof(INPUT)) == 1;
}
}

void Controller::setState(const std::vector<float>& palm,
                          const std::vector<float>& handpose)
{
    auto palm_bounds  = getPalmBoundingBox(palm);
    auto thumb_top    = getHandJointCoords(handpose, THUMB_JOINT3);
    auto thumb_mid    = getHandJointCoords(handpose, THUMB_JOINT2);

    _active = point_in_bounds(thumb_top, palm_bounds) &&
              point_in_bounds(thumb_mid, palm_bounds);
}

cv::Point Controller::camToScreenPoint(cv::Point camPoint)
{
    cv::Point2f cam_point_f = camPoint;
    auto fsw = static_cast<float>(SCREEN_W);
    auto fsh = static_cast<float>(SCREEN_H);
    // calculate screen pixel
    int sx = static_cast<int>(fsw * (cam_point_f.x + 0.5f) / c_camw); 
    int sy = static_cast<int>(fsh * (cam_point_f.y + 0.5f) / c_camh); 

    return cv::Point{sx, sy};
}
