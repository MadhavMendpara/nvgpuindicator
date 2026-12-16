#include "icon.h"
#include <shellapi.h>
#include <dbt.h>
#include <strsafe.h>

namespace {
using gpu::State;
constexpr UINT trayMessage = WM_APP + 1;
constexpr UINT_PTR poll = 1;
constexpr UINT_PTR settle = 2;
constexpr wchar_t runKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t appName[] = L"GPU Indicator";
constexpr wchar_t windowClass[] = L"GPUIndicator.RTX4050.Tray";
UINT taskbarCreated;
gpu::Monitor monitor;
NOTIFYICONDATAW tray = {};
bool installed = false, suspended = false;
UINT retry = 2000;

// Opt-in, current user only. Refuse to replace an unrelated startup command.
enum class Startup { Off, On, Unavailable };
Startup startup(bool toggle = false) {
    wchar_t path[MAX_PATH], command[MAX_PATH + 3], existing[MAX_PATH + 3];
    DWORD len = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (!len || len >= MAX_PATH || len + 2 > 260) return Startup::Unavailable;
    StringCchPrintfW(command, ARRAYSIZE(command), L"\"%s\"", path);
    DWORD bytes = sizeof(existing);
    LSTATUS rc = RegGetValueW(HKEY_CURRENT_USER, runKey, L"GPUIndicator4050",
        RRF_RT_REG_SZ, nullptr, existing, &bytes);
    if (rc == ERROR_FILE_NOT_FOUND) {
        if (!toggle) return Startup::Off;
        rc = RegSetKeyValueW(HKEY_CURRENT_USER, runKey, L"GPUIndicator4050",
                            REG_SZ, command, (len + 3)*sizeof(wchar_t));
        return rc == ERROR_SUCCESS ? Startup::On : Startup::Unavailable;
    }
    if (rc != ERROR_SUCCESS || lstrcmpiW(command, existing)) return Startup::Unavailable;
    if (!toggle) return Startup::On;
    rc = RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey, L"GPUIndicator4050");
    return rc == ERROR_SUCCESS ? Startup::Off : Startup::Unavailable;
}

void refresh(HWND window, bool rescan, bool redraw = false) {
    if (suspended) return;
    auto current = monitor.read(rescan);
    wchar_t tip[128] = {};
    StringCchPrintfW(tip, ARRAYSIZE(tip), L"RTX 4050  \u00b7  %s", current.text);
    if (current.detail) {
        wchar_t code[32];
        StringCchPrintfW(code, ARRAYSIZE(code), L" (%lu)", current.detail);
        StringCchCatW(tip, ARRAYSIZE(tip), code);
    }
    if (!installed || redraw || lstrcmpW(tip, tray.szTip)) {
        HICON next = makeIcon(current.state);
        if (next) {
            HICON old = tray.hIcon;
            tray.hIcon = next;
            StringCchCopyW(tray.szTip, ARRAYSIZE(tray.szTip), tip);
            if (installed && !Shell_NotifyIconW(NIM_MODIFY, &tray)) installed = false;
            if (!installed) installed = Shell_NotifyIconW(NIM_ADD, &tray) != FALSE;
            if (old) DestroyIcon(old);
        } else {
            SetTimer(window, poll, 5000, nullptr);
            return;
        }
    }
    UINT delay = 5000;
    if (!installed || current.state == State::Unknown || current.state == State::Error) {
        delay = retry;
        retry = retry >= 30000 ? 60000 : retry*2;
    } else {
        retry = 2000;
        if (current.state == State::On) delay = 2000;
        // Device broadcasts normally arrive first. Recover from missed events.
        if (current.state == State::Absent || current.state == State::Disabled) delay = 60000;
    }
    SetTimer(window, poll, delay, nullptr);
}

void showMenu(HWND window, POINT point) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    const auto setting = startup();
    AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, tray.szTip);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 1, L"&Refresh");
    AppendMenuW(menu, MF_STRING | (setting == Startup::On ? MF_CHECKED : 0) |
        (setting == Startup::Unavailable ? MF_GRAYED : 0), 2, L"Start at &sign-in");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 3, L"E&xit");
    SetForegroundWindow(window);
    int choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN,
        point.x, point.y, 0, window, nullptr);
    DestroyMenu(menu);
    PostMessageW(window, WM_NULL, 0, 0);
    if (choice == 1) refresh(window, true);
    if (choice == 2 && startup(true) == Startup::Unavailable)
        MessageBoxW(window, L"Could not change the sign-in setting.", appName, MB_ICONWARNING);
    if (choice == 3) DestroyWindow(window);
}

LRESULT CALLBACK windowProc(HWND window, UINT msg, WPARAM w, LPARAM l) {
    if (taskbarCreated && msg == taskbarCreated) {
        installed = false;
        refresh(window, true);
        return 0;
    }
    switch (msg) {
        case trayMessage:
            if (l == WM_RBUTTONUP || l == WM_LBUTTONUP || l == WM_CONTEXTMENU ||
                l == NIN_KEYSELECT) {
                POINT pt = {};
                GetCursorPos(&pt);
                showMenu(window, pt);
            }
            return 0;
        case WM_TIMER:
            if (w == settle) KillTimer(window, settle);
            refresh(window, w == settle);
            return 0;
        case WM_DEVICECHANGE:
            if (!suspended && (w == DBT_DEVNODES_CHANGED || w == DBT_DEVICEARRIVAL ||
                w == DBT_DEVICEREMOVECOMPLETE)) SetTimer(window, settle, 400, nullptr);
            break;
        case WM_POWERBROADCAST:
            if (w == PBT_APMSUSPEND) {
                suspended = true;
                KillTimer(window, poll);
                KillTimer(window, settle);
            } else if (w == PBT_APMRESUMEAUTOMATIC || w == PBT_APMRESUMESUSPEND ||
                       w == PBT_APMRESUMECRITICAL) {
                suspended = false;
                refresh(window, true);
                SetTimer(window, settle, 1500, nullptr);
            } else if (w == PBT_APMPOWERSTATUSCHANGE && !suspended) {
                SetTimer(window, settle, 400, nullptr);
            }
            return TRUE;
        case WM_THEMECHANGED:
        case WM_SETTINGCHANGE:
        case WM_DISPLAYCHANGE:
            if (tray.hWnd) refresh(window, true, true);
            return 0;
        case WM_DESTROY:
            if (installed) Shell_NotifyIconW(NIM_DELETE, &tray);
            if (tray.hIcon) DestroyIcon(tray.hIcon);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(window, msg, w, l);
}
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int) {
    HANDLE single = CreateMutexW(nullptr, FALSE, L"Local\\GPUIndicator.RTX4050");
    if (!single) return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    SetProcessDPIAware();
    taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW wc = {};
    wc.hInstance = instance;
    wc.lpszClassName = windowClass;
    wc.lpfnWndProc = windowProc;
    if (!RegisterClassW(&wc)) return 2;
    // Hidden top-level window receives power and device broadcasts.
    HWND window = CreateWindowExW(WS_EX_TOOLWINDOW, windowClass, appName, WS_POPUP,
        0, 0, 0, 0, nullptr, nullptr, instance, nullptr);
    if (!window) return 3;
    tray.cbSize = sizeof(tray);
    tray.hWnd = window;
    tray.uID = 1;
    tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    tray.uCallbackMessage = trayMessage;
    refresh(window, true);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    CloseHandle(single);
    return 0;
}
