#include "TrayIcon.hpp"
#include "utils/Utility.hpp"

namespace camcursor
{

namespace
{
constexpr UINT TRAY_WINDOW_UID  = 1;
constexpr UINT WM_TRAY_CALLBACK = WM_APP + 1;
constexpr UINT ID_CLOSE         = 1;
constexpr wchar_t CLASS_NAME[]  = L"cam-cursor-tray";

void showAndTrackContextMenu(HWND hwnd)
{
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, ID_CLOSE, L"Close");

    POINT cursor{};
    GetCursorPos(&cursor);
    // without these two the menu won't close when clicking elsewhere (documented Win32 quirk)
    SetForegroundWindow(hwnd);
    const UINT cmd = static_cast<UINT>(TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON,
                                                      cursor.x, cursor.y, 0, hwnd, nullptr));
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);

    if(cmd == ID_CLOSE)
    {
        // signal with the latch that closing was initiated
        reinterpret_cast<std::latch*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA))->count_down();
        // destroy our invisible window
        DestroyWindow(hwnd);
        UnregisterClassW(CLASS_NAME, GetModuleHandleW(nullptr));
    }
}

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    if(msg == WM_TRAY_CALLBACK && LOWORD(lparam) == WM_RBUTTONUP)
    {
        showAndTrackContextMenu(hwnd);
        return 0;
    }
    if(msg == WM_DESTROY)
    {
        PostQuitMessage(0); // initiate GetMessage loop quit
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

HWND createTrayWindow(std::latch* closing_initiation_latch)
{
    HINSTANCE hinst = GetModuleHandleW(nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = wndProc;
    wc.hInstance     = hinst;
    wc.lpszClassName = CLASS_NAME;
    auto reg_status  =  RegisterClassExW(&wc); // like creating a class (not an instance)
    assertFatal(reg_status != 0, "Tray: RegisterClassExW failed");

    // hidden top-level window, never shown. Not HWND_MESSAGE: SetForegroundWindow
    // fails on message-only windows and the menu would not dismiss.
    auto wnd = CreateWindowExW(0, CLASS_NAME, L"cam-cursor", 0, 0, 0, 0, 0,
                             nullptr, nullptr, hinst, nullptr); // and here we create an instance
    assertFatal(wnd != nullptr, "Tray: CreateWindowExW failed");
    SetWindowLongPtrW(wnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(closing_initiation_latch));
    
    return wnd;
}   

BOOL createTrayIcon(NOTIFYICONDATAW* nid, HWND wnd)
{
    nid->cbSize           = sizeof(*nid);
    nid->hWnd             = wnd;
    nid->uID              = TRAY_WINDOW_UID;
    nid->uFlags           = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid->uCallbackMessage = WM_TRAY_CALLBACK;
    // ponytail: stock icon until assets/tray.ico exists, then load it from a .rc resource
    nid->hIcon            = LoadIcon(nullptr, IDI_APPLICATION);
    wcscpy_s(nid->szTip, L"cam-cursor");
    return Shell_NotifyIconW(NIM_ADD, nid);
}

void pumpMessages()
{
    MSG msg{};
    BOOL ret{};
    while((ret = GetMessageW(&msg, nullptr, 0, 0)))
    {
        if(ret == -1)
            fatalError("GetMessageW failed in pumpMessages. Check m_hwnd.");

        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

} // namespace

TrayIcon::TrayIcon()
    : m_running_thread_ready{1},
      m_close_initiated{1},
      m_running_thread{&TrayIcon::runningThreadJob, this}
{
    m_running_thread_ready.wait();   
}

TrayIcon::~TrayIcon()
{
    // triggers destroy window with WM_DESTROY down the line. its here 
    // for the case of main ending in a way that is not the menu
    PostMessageW(m_hwnd, WM_CLOSE, 0,0); // signal window to close
    Shell_NotifyIconW(NIM_DELETE, &m_nid); // signal destroy icon 
    
    m_running_thread.join();
}

void TrayIcon::runningThreadJob()
{
    m_hwnd = createTrayWindow(&m_close_initiated);

    auto status = createTrayIcon(&m_nid, m_hwnd);
    assertFatal(status != FALSE, "Tray: Shell_NotifyIconW failed");

    m_running_thread_ready.count_down();

    pumpMessages();
}
} // namespace camcursor
