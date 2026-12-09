#include "TrayIcon.hpp"
#include "Utility.hpp"

namespace camcursor
{

namespace
{
constexpr UINT WM_TRAY_CALLBACK = WM_APP + 1;
constexpr UINT ID_CLOSE         = 1;
constexpr wchar_t CLASS_NAME[]  = L"cam-cursor-tray";

void showContextMenu(HWND hwnd)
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
        *reinterpret_cast<bool*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA)) = true;
    }
}

LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    if(msg == WM_TRAY_CALLBACK && LOWORD(lparam) == WM_RBUTTONUP)
    {
        showContextMenu(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}
} // namespace

TrayIcon::TrayIcon(bool& close_requested)
{
    HINSTANCE hinst = GetModuleHandleW(nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = wndProc;
    wc.hInstance     = hinst;
    wc.lpszClassName = CLASS_NAME;
    assertFatal(RegisterClassExW(&wc) != 0, "Tray: RegisterClassExW failed");

    // hidden top-level window, never shown. Not HWND_MESSAGE: SetForegroundWindow
    // fails on message-only windows and the menu would not dismiss.
    m_hwnd = CreateWindowExW(0, CLASS_NAME, L"cam-cursor", 0, 0, 0, 0, 0,
                             nullptr, nullptr, hinst, nullptr);
    assertFatal(m_hwnd != nullptr, "Tray: CreateWindowExW failed");
    SetWindowLongPtrW(m_hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&close_requested));

    m_nid.cbSize           = sizeof(m_nid);
    m_nid.hWnd             = m_hwnd;
    m_nid.uID              = 1;
    m_nid.uFlags           = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    m_nid.uCallbackMessage = WM_TRAY_CALLBACK;
    // ponytail: stock icon until assets/tray.ico exists, then load it from a .rc resource
    m_nid.hIcon            = LoadIcon(nullptr, IDI_APPLICATION);
    wcscpy_s(m_nid.szTip, L"cam-cursor");
    assertFatal(Shell_NotifyIconW(NIM_ADD, &m_nid) != FALSE, "Tray: Shell_NotifyIconW failed");
}

TrayIcon::~TrayIcon()
{
    Shell_NotifyIconW(NIM_DELETE, &m_nid);
    DestroyWindow(m_hwnd);
    UnregisterClassW(CLASS_NAME, GetModuleHandleW(nullptr));
}

void TrayIcon::pumpMessages()
{
    MSG msg{};
    while(PeekMessageW(&msg, m_hwnd, 0, 0, PM_REMOVE))
    {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

} // namespace camcursor
