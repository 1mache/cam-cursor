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

cv::Point2f Controller::getTrackingPoint(const std::vector<float>& palm) const
{
    return
        {
            palm[BOX_X1] + (palm[BOX_X2] - palm[BOX_X1]) / 2.0f,
            palm[BOX_Y1] + (palm[BOX_Y2] - palm[BOX_Y1]) / 2.0f
        };
}

void Controller::setState(const std::vector<float>& palm,
                          const std::vector<float>& handpose)
{
    auto palm_bounds  = getPalmBoundingBox(palm);
    auto thumb_top    = getHandJointCoords(handpose, THUMB_JOINT3);
    auto thumb_mid    = getHandJointCoords(handpose, THUMB_JOINT2);

    _active = point_in_bounds(thumb_top, palm_bounds) &&
              point_in_bounds(thumb_mid, palm_bounds);

    if(_active)
    {
        POINT cursorpoint;
        //TODO: handle error
        assert(GetCursorPos(&cursorpoint) != 0 && "Failed to get Cursor position");
        _prev_cursorpos = cv::Point2f(cursorpoint.x, cursorpoint.y);
    }
}
