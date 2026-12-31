#if defined(_WIN32) || defined(_WIN64)
#include "include/Windows.hpp"

namespace co::PRIVATE_DETAILS{
    native_handle::native_handle(){
        hOriginalOut  = GetStdHandle(STD_OUTPUT_HANDLE);
        hInput        = CreateFileW(
            L"CONIN$",
            GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr,
            OPEN_EXISTING,
            0,
            nullptr
        );
        hScreenBuffer = CreateConsoleScreenBuffer(
            GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr,
            CONSOLE_TEXTMODE_BUFFER,
            nullptr
        );
        hwnd = GetConsoleWindow();
        charBuffer = nullptr;
        originalFont.cbSize = sizeof(CONSOLE_FONT_INFOEX);
        GetCurrentConsoleFontEx(hOriginalOut, FALSE, &originalFont);
        GetConsoleMode(hInput, &originalInputMode);
        originalWindowStyle = GetWindowLong(hwnd, GWL_STYLE);
        CONSOLE_SCREEN_BUFFER_INFO csbi{};
        if (GetConsoleScreenBufferInfo(hOriginalOut, &csbi)) {
            writeRegion = csbi.srWindow;
        }
    }

    native_handle::~native_handle() noexcept{
        if (hInput != INVALID_HANDLE_VALUE && hInput != nullptr) {
            SetConsoleMode(hInput, originalInputMode);
        }
        if (hwnd != nullptr) {
            SetWindowLong(hwnd, GWL_STYLE, originalWindowStyle);
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
        }
        if (hOriginalOut != INVALID_HANDLE_VALUE && hOriginalOut != nullptr) {
            SetConsoleActiveScreenBuffer(hOriginalOut);
            SetCurrentConsoleFontEx(hOriginalOut, FALSE, &originalFont);
        }
        if (hScreenBuffer != INVALID_HANDLE_VALUE && hScreenBuffer != nullptr) {
            CloseHandle(hScreenBuffer);
            hScreenBuffer = nullptr;
        }
        delete[] charBuffer;
        charBuffer = nullptr;
    }
}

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

    // 
}

namespace co::Engine {
    FrameBuffer::FrameBuffer(std::uint32_t w, std::uint32_t h, const co::PRIVATE_DETAILS::WCHAR_T& title)
        : titlebar(title)
        , hconsole(new co::PRIVATE_DETAILS::native_handle())
        , recording_buffer(nullptr)
        , buffer(nullptr)
        , mouse{}
        , ScreenWidth(w)
        , ScreenHeight(h)
        , ThreadData{} {
        const std::size_t totalCells = static_cast<std::size_t>(ScreenWidth) * static_cast<std::size_t>(ScreenHeight);
        if (totalCells > 0) {
            buffer = new co::cell[totalCells]{};
            hconsole->charBuffer = new CHAR_INFO[totalCells]{};
        }

        // Configure Win32 screen buffer size, window rect, and input flags
        SMALL_RECT minRect = { 0, 0, 1, 1 };
        SetConsoleWindowInfo(hconsole->hScreenBuffer, TRUE, &minRect);

        COORD bufferSize = { static_cast<SHORT>(ScreenWidth), static_cast<SHORT>(ScreenHeight) };
        hconsole->writeRegion = { 0, 0, static_cast<SHORT>(ScreenWidth - 1), static_cast<SHORT>(ScreenHeight - 1) };

        SetConsoleScreenBufferSize(hconsole->hScreenBuffer, bufferSize);
        SetConsoleWindowInfo(hconsole->hScreenBuffer, TRUE, &hconsole->writeRegion);
        SetConsoleActiveScreenBuffer(hconsole->hScreenBuffer);

        DWORD mode = ENABLE_EXTENDED_FLAGS | ENABLE_WINDOW_INPUT | ENABLE_MOUSE_INPUT;
        SetConsoleMode(hconsole->hInput, mode);

        if (titlebar.buffer != nullptr) {
            SetConsoleTitleW(titlebar.buffer);
        }

        ThreadData.Frames_Rec.store(0, std::memory_order_relaxed);
        ThreadData.record_mode.store(static_cast<co::Status::RecordingState>(0), std::memory_order_relaxed);
        ThreadData.target_fps.store(120, std::memory_order_relaxed);
    }

    FrameBuffer::~FrameBuffer() noexcept {
        delete[] buffer;
        buffer = nullptr;
        delete hconsole;
        hconsole = nullptr;
    }

    void FrameBuffer::start() {
        if (!on_user_create()) return;
        ThreadData.running.store(true, std::memory_order_relaxed);
        TM::Nanoseconds<> prevTime = TM::HighPrecisionTimer::now();
        while (ThreadData.running.load(std::memory_order_relaxed)) {
            TM::Nanoseconds<> currentTime = TM::HighPrecisionTimer::now();
            TM::Nanoseconds<> deltaNs = currentTime - prevTime;
            float dt = TM::Seconds<float>(deltaNs).count;
            ThreadData.current_fps.store((dt > 0.0f) ? (1.0f / dt) : 0.0f, std::memory_order_relaxed);
            prevTime = currentTime;

            // 1. Reset per-frame edge states and poll console input queue
            for (std::size_t i = 0; i < 4; ++i) {
                keys_pressed[i]  = 0;
                keys_released[i] = 0;
            }
            poll_events();

            if (ThreadData.record_mode.load(std::memory_order_acquire) == co::Status::RecordingState::Recording) {
                std::uint64_t idx = ThreadData.Frames_Rec.load(std::memory_order_relaxed);
                if (recording_buffer != nullptr) {
                    co::Status::Replay& frame = recording_buffer[idx];
                    for (std::size_t i = 0; i < 4; ++i) {
                        frame.keys_pressed[i]  = keys_pressed[i];
                        frame.keys_held[i]     = keys_held[i];
                        frame.keys_released[i] = keys_released[i];
                    }
                    frame.mouse = mouse;
                    frame.dt    = dt;
                }
            }

            // 2. Calculate
            if (!on_user_update(dt)) ThreadData.running.store(false, std::memory_order_relaxed);

            // 3. Draw to console screen buffer
            present();
            mouse.EndFrame();

            // 4. Frame rate limiting
            std::uint16_t fps = static_cast<std::uint16_t>(ThreadData.target_fps.load(std::memory_order_relaxed));
            if (fps > 0) {
                TM::Nanoseconds<> targetDuration(1'000'000'000ULL / static_cast<std::uint64_t>(fps));
                TM::Nanoseconds<> elapsed = TM::HighPrecisionTimer::now() - currentTime;
                if (elapsed.count < targetDuration.count) {
                    TM::sleep(targetDuration - elapsed);
                }
            }
        }
        on_user_destroy();
    }


    void FrameBuffer::stop() noexcept {
        ThreadData.running.store(false, std::memory_order_release);
    }

    co::Status::MemoryDump FrameBuffer::freeze() const noexcept {
        co::Status::MemoryDump dump{};

        for (std::size_t i = 0; i < 4; ++i) {
            dump.keys_pressed[i]  = keys_pressed[i];
            dump.keys_held[i]     = keys_held[i];
            dump.keys_released[i] = keys_released[i];
        }

        dump.buffer = buffer;
        try {
            dump.date = reinterpret_cast<co::TimeStap*>(
                new TM_PRIVATE_DETAILS::DATETIME(TM::SystemTime::getcurrenttime())
            );
        } catch (...) {
            dump.date = nullptr;
        }
        dump.width           = ScreenWidth;
        dump.height          = ScreenHeight;
        dump.target_fps      = ThreadData.target_fps.load(std::memory_order_relaxed);
        dump.current_fps     = ThreadData.current_fps.load(std::memory_order_relaxed);
        dump.instatenous_fps = (dump.current_fps > 0.0f) ? (1.0f / dump.current_fps) : 0.0f;
        dump.mouse           = mouse;
        dump.rec             = ThreadData.record_mode.load(std::memory_order_relaxed);
        return dump;
    }

    // PRIVATE AFFAIRS

    void FrameBuffer::poll_keys() noexcept {
        std::uint64_t newKeyState[4]{};

        for (std::uint16_t vk = 0; vk < 256; ++vk) {
            if (GetAsyncKeyState(vk) & 0x8000) {
                newKeyState[vk >> 6] |= (1ULL << (vk & 63));
            }
        }

        for (std::size_t i = 0; i < 4; ++i) {
            keys_pressed[i]  = newKeyState[i] & ~keys_held[i];
            keys_released[i] = ~newKeyState[i] & keys_held[i];
            keys_held[i]     = newKeyState[i];
        }
    }

    void FrameBuffer::poll_mouse() noexcept {
        POINT pt{};
        if (!GetCursorPos(&pt)) {
            return;
        }

        if (!ScreenToClient(hconsole->hwnd, &pt)) {
            return;
        }

        // Convert client pixel coordinates to console character cell coordinates
        CONSOLE_FONT_INFO fontInfo{};
        if (!GetCurrentConsoleFont(hconsole->hScreenBuffer, FALSE, &fontInfo)) {
            return;
        }

        COORD fontSize = GetConsoleFontSize(hconsole->hScreenBuffer, fontInfo.nFont);
        if (fontSize.X <= 0 || fontSize.Y <= 0) {
            return;
        }

        std::uint16_t cellX = static_cast<std::uint16_t>(pt.x < 0 ? 0 : pt.x / fontSize.X);
        std::uint16_t cellY = static_cast<std::uint16_t>(pt.y < 0 ? 0 : pt.y / fontSize.Y);

        if (cellX >= ScreenWidth) {
            cellX = static_cast<std::uint16_t>(ScreenWidth - 1);
        }
        if (cellY >= ScreenHeight) {
            cellY = static_cast<std::uint16_t>(ScreenHeight - 1);
        }

        mouse.deltaX  = cellX - mouse.x;
        mouse.deltaY  = cellY - mouse.y;
        mouse.isMoved = (mouse.deltaX != 0 || mouse.deltaY != 0);
        mouse.x       = cellX;
        mouse.y       = cellY;

        // Poll mouse button states (matching co::MouseButton bitmask)
        std::uint8_t btnMask = 0;
        if (GetAsyncKeyState(VK_LBUTTON)  & 0x8000) btnMask |= static_cast<std::uint8_t>(co::MouseButton::Left);
        if (GetAsyncKeyState(VK_RBUTTON)  & 0x8000) btnMask |= static_cast<std::uint8_t>(co::MouseButton::Right);
        if (GetAsyncKeyState(VK_MBUTTON)  & 0x8000) btnMask |= static_cast<std::uint8_t>(co::MouseButton::Middle);
        if (GetAsyncKeyState(VK_XBUTTON1) & 0x8000) btnMask |= static_cast<std::uint8_t>(co::MouseButton::Button4);
        if (GetAsyncKeyState(VK_XBUTTON2) & 0x8000) btnMask |= static_cast<std::uint8_t>(co::MouseButton::Button5);

        mouse.buttons = static_cast<co::MouseButton>(btnMask);
    }

    void FrameBuffer::poll_events() noexcept {
        DWORD eventsAvailable = 0;
        if (!GetNumberOfConsoleInputEvents(hconsole->hInput, &eventsAvailable) || eventsAvailable == 0) {
            return;
        }

        INPUT_RECORD inBuf[64];
        DWORD eventsRead = 0;

        while (eventsAvailable > 0) {
            DWORD toRead = (eventsAvailable > 64) ? 64 : eventsAvailable;
            if (!ReadConsoleInputW(hconsole->hInput, inBuf, toRead, &eventsRead) || eventsRead == 0) {
                break;
            }
            eventsAvailable -= eventsRead;

            for (DWORD i = 0; i < eventsRead; ++i) {
                switch (inBuf[i].EventType) {
                    case KEY_EVENT: {
                        const auto& k = inBuf[i].Event.KeyEvent;
                        WORD vk = k.wVirtualKeyCode;
                        if (vk < 256) {
                            std::size_t idx = vk >> 6;
                            std::uint64_t mask = 1ULL << (vk & 63);
                            if (k.bKeyDown) {
                                if ((keys_held[idx] & mask) == 0) {
                                    keys_pressed[idx] |= mask;
                                }
                                keys_held[idx] |= mask;
                            } else {
                                keys_held[idx] &= ~mask;
                                keys_released[idx] |= mask;
                            }
                        }
                        break;
                    }

                    case MOUSE_EVENT: {
                        const auto& m = inBuf[i].Event.MouseEvent;
                        std::uint16_t newX = static_cast<std::uint16_t>(m.dwMousePosition.X < 0 ? 0 : m.dwMousePosition.X);
                        std::uint16_t newY = static_cast<std::uint16_t>(m.dwMousePosition.Y < 0 ? 0 : m.dwMousePosition.Y);

                        mouse.deltaX  = newX - mouse.x;
                        mouse.deltaY  = newY - mouse.y;
                        mouse.isMoved = (mouse.deltaX != 0 || mouse.deltaY != 0);
                        mouse.x       = newX;
                        mouse.y       = newY;

                        if (m.dwEventFlags & DOUBLE_CLICK) {
                            mouse.isDoubleClick = true;
                        }
                        if (m.dwEventFlags & MOUSE_WHEELED) {
                            short delta = static_cast<short>(HIWORD(m.dwButtonState));
                            mouse.scrollY += static_cast<float>(delta) / WHEEL_DELTA;
                        }
                        if (m.dwEventFlags & MOUSE_HWHEELED) {
                            short delta = static_cast<short>(HIWORD(m.dwButtonState));
                            mouse.scrollX += static_cast<float>(delta) / WHEEL_DELTA;
                        }

                        mouse.buttons = static_cast<co::MouseButton>(m.dwButtonState & 0x1F);
                        break;
                    }

                    case WINDOW_BUFFER_SIZE_EVENT: {
                        COORD bufferSize = { static_cast<SHORT>(ScreenWidth), static_cast<SHORT>(ScreenHeight) };
                        SetConsoleScreenBufferSize(hconsole->hScreenBuffer, bufferSize);
                        SetConsoleWindowInfo(hconsole->hScreenBuffer, TRUE, &hconsole->writeRegion);
                        break;
                    }

                    case FOCUS_EVENT: {
                        if (!inBuf[i].Event.FocusEvent.bSetFocus) {
                            for (std::size_t k = 0; k < 4; ++k) {
                                keys_released[k] = keys_held[k];
                                keys_held[k]     = 0;
                                keys_pressed[k]  = 0;
                            }
                            mouse.buttons = static_cast<co::MouseButton>(0);
                        }
                        break;
                    }

                    default:
                        break;
                }
            }
        }
    }

    void FrameBuffer::present() noexcept {
        if (buffer == nullptr || hconsole == nullptr || hconsole->charBuffer == nullptr) return;

        const std::size_t totalCells = static_cast<std::size_t>(ScreenWidth) * static_cast<std::size_t>(ScreenHeight);

        for (std::size_t i = 0; i < totalCells; ++i) {
            hconsole->charBuffer[i].Char.UnicodeChar = static_cast<WCHAR>(buffer[i].character);
            hconsole->charBuffer[i].Attributes       = static_cast<WORD>(buffer[i].foreground | (buffer[i].background << 4));
        }

        COORD bufferSize = { static_cast<SHORT>(ScreenWidth), static_cast<SHORT>(ScreenHeight) };
        COORD bufferCoord = { 0, 0 };

        WriteConsoleOutputW(
            hconsole->hScreenBuffer,
            hconsole->charBuffer,
            bufferSize,
            bufferCoord,
            &hconsole->writeRegion
        );
    }

    void FrameBuffer::setTittleBar(const co::PRIVATE_DETAILS::WCHAR_T& title) {
        titlebar = title;
        if (titlebar.buffer != nullptr) {
            SetConsoleTitleW(titlebar.buffer);
        }
    }

}

#endif