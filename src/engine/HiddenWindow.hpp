#pragma once
#include <atomic>
#include <windows.h>
#include <shellapi.h>
#include <thread>
#include <latch>

class HiddenWindow
{
public:
    HiddenWindow();
    ~HiddenWindow();

    HiddenWindow(const HiddenWindow&) = delete;
    HiddenWindow& operator=(const HiddenWindow&) = delete;
private:
    HWND            m_hwnd {};
    NOTIFYICONDATAW m_nid {};
    std::latch      m_running_thread_ready;
    std::latch      m_close_initiated;
    std::thread     m_running_thread;


    // this will be run on the thread after
    // main signals to us that its ready
    void threadJob();
};