#if defined(_WIN32) || defined(_WIN64)

#ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
    #define NOMINMAX
#endif
#include <Windows.h>
#include "sudco.hpp"

namespace co::PRIVATE_DETAILS {
    struct native_handle {
        HANDLE hOriginalOut = INVALID_HANDLE_VALUE;
        HANDLE hScreenBuffer = INVALID_HANDLE_VALUE;
        HANDLE hInput = INVALID_HANDLE_VALUE;
        HWND hwnd = nullptr;
        CHAR_INFO* charBuffer = nullptr;
        CONSOLE_FONT_INFOEX originalFont{};
        DWORD originalInputMode = 0;
        LONG originalWindowStyle = 0;
        SMALL_RECT writeRegion{};
    };
}

#endif