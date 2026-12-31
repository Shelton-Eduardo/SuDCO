#ifndef SUDCO_LINUX_HPP
#define SUDCO_LINUX_HPP

#if defined(__linux__)

#ifndef _POSIX_C_SOURCE
    #define _POSIX_C_SOURCE 200809L
#endif

#include <csignal>
#include <cstddef>
#include <cstdint>
#include <signal.h>
#include <termios.h>
#include "sudco.hpp"
#include "tm.hpp"

namespace co::PRIVATE_DETAILS {
    struct native_handle {
        int inFd = -1;
        int outFd = -1;
        bool ownsInFd = false;
        bool ownsOutFd = false;

        termios originalTermios{};
        bool hasOriginalTermios = false;

        struct sigaction prevSigwinch{};
        bool hasPrevSigwinch = false;

        bool altScreenActive = false;
        bool cursorHidden = false;
        bool mouseEnabled = false;
        bool focusEnabled = false;
        bool kittyRequested = false;
        bool kittyKbdActive = false;
        bool focused = true;
        bool fullRedraw = true;

        std::uint32_t termCols = 0;
        std::uint32_t termRows = 0;

        co::cell* prevBuffer = nullptr;
        std::size_t prevBufferCells = 0;

        char* outBuf = nullptr;
        std::size_t outBufCapacity = 0;

        char inputBuf[512]{};
        std::size_t inputLen = 0;
        bool hasPendingEsc = false;
        std::uint64_t pendingEscTimeNs = 0;

        std::uint64_t legacyKeysHeld[4]{};

        std::uint64_t lastClickTimeNs = 0;
        std::uint16_t lastClickX = 0;
        std::uint16_t lastClickY = 0;
        co::MouseButton lastClickBtn = static_cast<co::MouseButton>(0);

        void* x11Lib = nullptr;
        void* x11Display = nullptr;
        bool x11Tried = false;

        native_handle();
        ~native_handle() noexcept;

        native_handle(const native_handle&) = delete;
        native_handle& operator=(const native_handle&) = delete;
        native_handle(native_handle&&) = delete;
        native_handle& operator=(native_handle&&) = delete;
    };
}

#endif // __linux__

#endif // SUDCO_LINUX_HPP
