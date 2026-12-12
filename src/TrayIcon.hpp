#pragma once
#include <windows.h>
#include <shellapi.h>
#include <atomic>
#include <thread>
#include <latch>

namespace camcursor
{

// Notification area (tray) icon. Right-click shows a menu with "Close",
// which sets the bool passed to the constructor.
class TrayIcon
{
public:
    TrayIcon();
    ~TrayIcon();
    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;
    TrayIcon(TrayIcon&&) = delete;
    TrayIcon& operator=(TrayIcon&&) = delete;

    bool isCloseInitiated() {return m_close_initiated.try_wait();}
private:
    HWND            m_hwnd {};
    NOTIFYICONDATAW m_nid {};
    std::latch      m_running_thread_ready;
    std::latch      m_close_initiated;
    std::thread     m_running_thread;

    // function that runs in the thread
    // - create window and icon
    // - signal that were ready 
    // - monitor the icon for close request
    void runningThreadJob();
};

} // namespace camcursor
