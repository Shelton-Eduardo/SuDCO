#if defined(_WIN32) || defined(_WIN64)
#include "include/Windows.hpp"

namespace co::Status {
    Resolution getDimensions() noexcept {
        Resolution temp{};

        HWND hwnd = GetConsoleWindow();
        RECT rc{};
        bool isValidConsole = hwnd && IsWindowVisible(hwnd) && GetWindowRect(hwnd, &rc) &&
                              ((rc.right - rc.left) > 0) && ((rc.bottom - rc.top) > 0);

        if (!isValidConsole) {
            hwnd = GetForegroundWindow();
        }

        if (!hwnd) {
            hwnd = GetDesktopWindow();
        }

        HMONITOR hMonitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);

        MONITORINFOEXW mi{};
        mi.cbSize = sizeof(MONITORINFOEXW);
        if (!GetMonitorInfoW(hMonitor, &mi)) {
            return temp;
        }

        DEVMODEW dm{};
        dm.dmSize = sizeof(DEVMODEW);
        if (EnumDisplaySettingsExW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm, 0)) {
            temp.width = dm.dmPelsWidth;
            temp.height = dm.dmPelsHeight;
        }

        return temp;
    }
}

namespace co::Engine{
    FrameBuffer::FrameBuffer() : titlebar(L"FrameBuffer Engine"), hconsole(), recording_buffer(nullptr), buffer(nullptr), ScreenWidth(60), ScreenHeight(30), ThreadData(){}

    FrameBuffer::FrameBuffer(std::uint32_t w, std::uint32_t h, const co::PRIVATE_DETAILS::WCHAR_T& title) 
     : titlebar(title), hconsole(), recording_buffer(nullptr), buffer(nullptr), ScreenWidth(w), ScreenHeight(h), ThreadData(){}
}

#endif