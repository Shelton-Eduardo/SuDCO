#if defined(_WIN32) || defined(_WIN64)

#ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
    #define NOMINMAX
#endif
#include <Windows.h>
#include "sudco.hpp"
#include "tm.hpp"

namespace co::PRIVATE_DETAILS {
    struct native_handle{
        HANDLE hOriginalOut;
        HANDLE hInput;
        HANDLE hScreenBuffer;
        HWND hwnd;
        CHAR_INFO* charBuffer;
        CONSOLE_FONT_INFOEX originalFont{};
        DWORD originalInputMode;
        LONG originalWindowStyle;
        SMALL_RECT writeRegion;

        native_handle();
        ~native_handle() noexcept;
    };
}

#endif