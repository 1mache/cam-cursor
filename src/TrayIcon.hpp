#pragma once
#include <windows.h>
#include <shellapi.h>

namespace camcursor
{

// Notification area (tray) icon. Right-click shows a menu with "Close",
// which sets the bool passed to the constructor.
class TrayIcon
{
public:
    explicit TrayIcon(bool& close_requested);
    ~TrayIcon();
    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;
    TrayIcon(TrayIcon&&) = delete;
    TrayIcon& operator=(TrayIcon&&) = delete;

    // non-blocking, call once per main loop iteration
    void pumpMessages();

private:
    HWND m_hwnd {};
    NOTIFYICONDATAW m_nid {};
};

} // namespace camcursor
