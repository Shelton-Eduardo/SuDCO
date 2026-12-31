#if defined(__linux__)

#include "include/Linux.hpp"

#include <cerrno>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <new>
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

namespace {

// Async-signal-safe resize flag set by SIGWINCH handler
volatile sig_atomic_t g_sigwinchRaised = 0;

void sigwinchHandler(int /*signum*/) noexcept {
    g_sigwinchRaised = 1;
}

// Monotonic timestamp in nanoseconds (used for standalone ESC timeout & double-click)
std::uint64_t monotonicNowNs() noexcept {
    return TM::HighPrecisionTimer::now().count;
}

// Reliable blocking write handling EINTR and partial writes
void writeAll(int fd, const char* data, std::size_t len) noexcept {
    if (fd < 0 || data == nullptr || len == 0) {
        return;
    }
    std::size_t totalWritten = 0;
    while (totalWritten < len) {
        const ssize_t n = ::write(fd, data + totalWritten, len - totalWritten);
        if (n > 0) {
            totalWritten += static_cast<std::size_t>(n);
        } else if (n == -1 && errno == EINTR) {
            continue;
        } else {
            break;
        }
    }
}

void writeLiteral(int fd, const char* str) noexcept {
    if (str != nullptr) {
        writeAll(fd, str, std::strlen(str));
    }
}

bool envEquals(const char* name, const char* target) noexcept {
    const char* val = std::getenv(name);
    return (val != nullptr && std::strcmp(val, target) == 0);
}

// Win32 4-bit Console Color (IRGB / BGR) -> ANSI SGR Foreground / Background codes
constexpr int kWinToAnsiFg[16] = {
    30, 34, 32, 36, 31, 35, 33, 37,
    90, 94, 92, 96, 91, 95, 93, 97
};

constexpr int kWinToAnsiBg[16] = {
    40,  44,  42,  46,  41,  45,  43,  47,
    100, 104, 102, 106, 101, 105, 103, 107
};

// Zero-locale UTF-32/wchar_t -> UTF-8 encoder
std::size_t encodeUtf8(std::uint32_t cp, char out[4]) noexcept {
    // Replace NUL, C0/DEL/C1 control chars, UTF-16 surrogates, and out-of-range values
    if (cp == 0 || cp < 0x20 || (cp >= 0x7F && cp <= 0x9F) ||
        (cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF) {
        out[0] = ' ';
        return 1;
    }
    if (cp <= 0x7F) {
        out[0] = static_cast<char>(cp);
        return 1;
    }
    if (cp <= 0x7FF) {
        out[0] = static_cast<char>(0xC0u | (cp >> 6));
        out[1] = static_cast<char>(0x80u | (cp & 0x3Fu));
        return 2;
    }
    if (cp <= 0xFFFF) {
        out[0] = static_cast<char>(0xE0u | (cp >> 12));
        out[1] = static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
        out[2] = static_cast<char>(0x80u | (cp & 0x3Fu));
        return 3;
    }
    out[0] = static_cast<char>(0xF0u | (cp >> 18));
    out[1] = static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu));
    out[2] = static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu));
    out[3] = static_cast<char>(0x80u | (cp & 0x3Fu));
    return 4;
}

// Fast unsigned decimal integer formatter (no snprintf overhead in render loop)
std::size_t appendUInt(char* dst, std::uint32_t val) noexcept {
    char tmp[10];
    std::size_t n = 0;
    do {
        tmp[n++] = static_cast<char>('0' + (val % 10u));
        val /= 10u;
    } while (val != 0u);
    for (std::size_t i = 0; i < n; ++i) {
        dst[i] = tmp[n - 1 - i];
    }
    return n;
}

void appendColorSgr(char* dst, std::size_t& len, short color, bool isForeground) noexcept {
    if (color >= 0 && color < 16) {
        const int code = isForeground ? kWinToAnsiFg[color] : kWinToAnsiBg[color];
        dst[len++] = '\x1b';
        dst[len++] = '[';
        len += appendUInt(dst + len, static_cast<std::uint32_t>(code));
        dst[len++] = 'm';
    } else if (color >= 16 && color <= 255) {
        dst[len++] = '\x1b';
        dst[len++] = '[';
        dst[len++] = isForeground ? '3' : '4';
        dst[len++] = '8';
        dst[len++] = ';';
        dst[len++] = '5';
        dst[len++] = ';';
        len += appendUInt(dst + len, static_cast<std::uint32_t>(color));
        dst[len++] = 'm';
    } else {
        const int masked = static_cast<int>(color) & 0x0F;
        const int code = isForeground ? kWinToAnsiFg[masked] : kWinToAnsiBg[masked];
        dst[len++] = '\x1b';
        dst[len++] = '[';
        len += appendUInt(dst + len, static_cast<std::uint32_t>(code));
        dst[len++] = 'm';
    }
}

bool ensureOutCapacity(co::PRIVATE_DETAILS::native_handle* h, std::size_t needed) noexcept {
    if (h->outBuf != nullptr && h->outBufCapacity >= needed) {
        return true;
    }
    std::size_t newCap = (h->outBufCapacity == 0) ? 4096u : h->outBufCapacity;
    while (newCap < needed) {
        if (newCap > (static_cast<std::size_t>(-1) >> 1)) {
            return false;
        }
        newCap *= 2u;
    }
    char* grown = new (std::nothrow) char[newCap];
    if (grown == nullptr) {
        return false;
    }
    if (h->outBuf != nullptr && h->outBufCapacity > 0) {
        std::memcpy(grown, h->outBuf, h->outBufCapacity);
        delete[] h->outBuf;
    }
    h->outBuf = grown;
    h->outBufCapacity = newCap;
    return true;
}

void writeOscTitle(int outFd, const co::PRIVATE_DETAILS::WCHAR_T& title) noexcept {
    if (outFd < 0 || title.buffer == nullptr ||
        envEquals("TERM", "dumb") || envEquals("TERM", "linux")) {
        return;
    }
    char buf[1024];
    std::size_t len = 0;
    buf[len++] = '\x1b';
    buf[len++] = ']';
    buf[len++] = '0';
    buf[len++] = ';';

    constexpr std::size_t kMaxTitleBytes = sizeof(buf) - 6;
    for (std::uint32_t i = 0; title.buffer[i] != L'\0' && len < kMaxTitleBytes; ++i) {
        const std::uint32_t cp = static_cast<std::uint32_t>(title.buffer[i]);
        // Drop control characters to prevent terminal escape injection
        if (cp < 0x20 || cp == 0x7F || (cp >= 0x80 && cp <= 0x9F)) {
            continue;
        }
        char utf8[4];
        const std::size_t n = encodeUtf8(cp, utf8);
        if (len + n > kMaxTitleBytes) {
            break;
        }
        std::memcpy(buf + len, utf8, n);
        len += n;
    }
    buf[len++] = '\x07';
    writeAll(outFd, buf, len);
}

void queryTermSize(co::PRIVATE_DETAILS::native_handle* h) noexcept {
    struct winsize ws{};
    const int fd = (h->outFd >= 0) ? h->outFd : STDOUT_FILENO;
    if (::ioctl(fd, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0 && ws.ws_row > 0) {
        h->termCols = static_cast<std::uint32_t>(ws.ws_col);
        h->termRows = static_cast<std::uint32_t>(ws.ws_row);
    }
}

// Bitfield helpers matching keys_pressed / keys_held / keys_released layout
inline void setKeyBit(std::uint64_t arr[4], co::Keyboard key) noexcept {
    const std::uint8_t vk = static_cast<std::uint8_t>(key);
    arr[vk >> 6] |= (1ULL << (vk & 63));
}

inline void clearKeyBit(std::uint64_t arr[4], co::Keyboard key) noexcept {
    const std::uint8_t vk = static_cast<std::uint8_t>(key);
    arr[vk >> 6] &= ~(1ULL << (vk & 63));
}

inline bool testKeyBit(const std::uint64_t arr[4], co::Keyboard key) noexcept {
    const std::uint8_t vk = static_cast<std::uint8_t>(key);
    return (arr[vk >> 6] & (1ULL << (vk & 63))) != 0;
}

// Key press/release helper with Kitty real-edge vs legacy ANSI tracking
void recordKeyEvent(co::PRIVATE_DETAILS::native_handle* h,
                    std::uint64_t keysPressed[4],
                    std::uint64_t keysHeld[4],
                    std::uint64_t keysReleased[4],
                    const std::uint64_t prevLegacyHeld[4],
                    co::Keyboard key,
                    int eventType, // 1 = press, 2 = repeat, 3 = release
                    bool isKittyEvent) noexcept {
    if (key == co::Keyboard::None) {
        return;
    }

    const std::uint8_t vk = static_cast<std::uint8_t>(key);
    const std::size_t idx = vk >> 6;
    const std::uint64_t mask = 1ULL << (vk & 63);

    if (eventType == 3) {
        keysHeld[idx] &= ~mask;
        h->legacyKeysHeld[idx] &= ~mask;
        keysReleased[idx] |= mask;
    } else {
        const bool wasHeld = ((keysHeld[idx] | prevLegacyHeld[idx]) & mask) != 0;
        if (!wasHeld) {
            keysPressed[idx] |= mask;
        }
        keysHeld[idx] |= mask;
        if (isKittyEvent) {
            h->legacyKeysHeld[idx] &= ~mask;
        } else {
            h->legacyKeysHeld[idx] |= mask;
        }
    }

    // Mirror left/right modifiers into generic Shift / Control / Alt bits
    auto syncModifierPair = [&](co::Keyboard left, co::Keyboard right, co::Keyboard generic) {
        if (key != left && key != right) {
            return;
        }
        const bool anyDown = testKeyBit(keysHeld, left) || testKeyBit(keysHeld, right);
        const bool wasGenDown = testKeyBit(keysHeld, generic);
        if (anyDown) {
            if (!wasGenDown && !testKeyBit(prevLegacyHeld, generic)) {
                setKeyBit(keysPressed, generic);
            }
            setKeyBit(keysHeld, generic);
            if (!isKittyEvent) {
                setKeyBit(h->legacyKeysHeld, generic);
            } else {
                clearKeyBit(h->legacyKeysHeld, generic);
            }
        } else {
            clearKeyBit(keysHeld, generic);
            clearKeyBit(h->legacyKeysHeld, generic);
            if (wasGenDown) {
                setKeyBit(keysReleased, generic);
            }
        }
    };

    syncModifierPair(co::Keyboard::LeftShift,   co::Keyboard::RightShift,   co::Keyboard::Shift);
    syncModifierPair(co::Keyboard::LeftControl, co::Keyboard::RightControl, co::Keyboard::Control);
    syncModifierPair(co::Keyboard::LeftAlt,     co::Keyboard::RightAlt,     co::Keyboard::Alt);
}

// Parse semicolon-separated numeric CSI parameters, splitting optional ':' sub-parameters
struct CsiParams {
    std::uint32_t val[8]{};
    std::uint32_t sub1[8]{}; // First sub-parameter after ':' (e.g. event type in mods:event)
    bool hasSub1[8]{};
    std::size_t count = 0;
};

CsiParams parseCsiParams(const char* p, std::size_t len) noexcept {
    CsiParams out{};
    if (len == 0) {
        return out;
    }

    std::size_t i = 0;
    while (i <= len && out.count < 8) {
        std::uint32_t mainVal = 0;
        std::uint32_t subVal = 0;
        bool inSub = false;
        bool anySub = false;
        int subIndex = 0;

        while (i < len && p[i] != ';') {
            const char c = p[i];
            if (c == ':') {
                inSub = true;
                ++subIndex;
                if (subIndex == 1) {
                    anySub = true;
                }
            } else if (c >= '0' && c <= '9') {
                const std::uint32_t d = static_cast<std::uint32_t>(c - '0');
                if (!inSub) {
                    mainVal = (mainVal < 100000000u) ? (mainVal * 10u + d) : mainVal;
                } else if (subIndex == 1) {
                    subVal = (subVal < 100000000u) ? (subVal * 10u + d) : subVal;
                }
            }
            ++i;
        }

        out.val[out.count] = mainVal;
        out.sub1[out.count] = subVal;
        out.hasSub1[out.count] = anySub;
        ++out.count;

        if (i == len) {
            break;
        }
        ++i; // skip ';'
    }
    return out;
}

co::Keyboard mapUnicodeOrKittyKey(std::uint32_t code) noexcept {
    if (code >= 'a' && code <= 'z') {
        return static_cast<co::Keyboard>(code - 32u);
    }
    if (code >= 'A' && code <= 'Z') {
        return static_cast<co::Keyboard>(code);
    }
    if (code >= '0' && code <= '9') {
        return static_cast<co::Keyboard>(code);
    }

    switch (code) {
        case 8:     return co::Keyboard::Backspace;
        case 9:     return co::Keyboard::Tab;
        case 10:    return co::Keyboard::Enter;
        case 13:    return co::Keyboard::Enter;
        case 27:    return co::Keyboard::Escape;
        case 32:    return co::Keyboard::Space;
        case 127:   return co::Keyboard::Backspace;

        // Kitty functional key private-use code points (57344..57454)
        case 57344: return co::Keyboard::Escape;
        case 57345: return co::Keyboard::Enter;
        case 57346: return co::Keyboard::Tab;
        case 57347: return co::Keyboard::Backspace;
        case 57348: return co::Keyboard::Insert;
        case 57349: return co::Keyboard::Delete;
        case 57350: return co::Keyboard::Left;
        case 57351: return co::Keyboard::Right;
        case 57352: return co::Keyboard::Up;
        case 57353: return co::Keyboard::Down;
        case 57354: return co::Keyboard::PageUp;
        case 57355: return co::Keyboard::PageDown;
        case 57356: return co::Keyboard::Home;
        case 57357: return co::Keyboard::End;
        case 57358: return co::Keyboard::CapsLock;
        case 57362: return co::Keyboard::Pause;

        case 57364: return co::Keyboard::F1;
        case 57365: return co::Keyboard::F2;
        case 57366: return co::Keyboard::F3;
        case 57367: return co::Keyboard::F4;
        case 57368: return co::Keyboard::F5;
        case 57369: return co::Keyboard::F6;
        case 57370: return co::Keyboard::F7;
        case 57371: return co::Keyboard::F8;
        case 57372: return co::Keyboard::F9;
        case 57373: return co::Keyboard::F10;
        case 57374: return co::Keyboard::F11;
        case 57375: return co::Keyboard::F12;

        case 57399: return co::Keyboard::Numpad0;
        case 57400: return co::Keyboard::Numpad1;
        case 57401: return co::Keyboard::Numpad2;
        case 57402: return co::Keyboard::Numpad3;
        case 57403: return co::Keyboard::Numpad4;
        case 57404: return co::Keyboard::Numpad5;
        case 57405: return co::Keyboard::Numpad6;
        case 57406: return co::Keyboard::Numpad7;
        case 57407: return co::Keyboard::Numpad8;
        case 57408: return co::Keyboard::Numpad9;
        case 57409: return co::Keyboard::Decimal;
        case 57410: return co::Keyboard::Divide;
        case 57411: return co::Keyboard::Multiply;
        case 57412: return co::Keyboard::Subtract;
        case 57413: return co::Keyboard::Add;
        case 57414: return co::Keyboard::Enter;
        case 57417: return co::Keyboard::Left;
        case 57418: return co::Keyboard::Right;
        case 57419: return co::Keyboard::Up;
        case 57420: return co::Keyboard::Down;
        case 57421: return co::Keyboard::PageUp;
        case 57422: return co::Keyboard::PageDown;
        case 57423: return co::Keyboard::Home;
        case 57424: return co::Keyboard::End;
        case 57425: return co::Keyboard::Insert;
        case 57426: return co::Keyboard::Delete;

        case 57441: return co::Keyboard::LeftShift;
        case 57442: return co::Keyboard::LeftControl;
        case 57443: return co::Keyboard::LeftAlt;
        case 57447: return co::Keyboard::RightShift;
        case 57448: return co::Keyboard::RightControl;
        case 57449: return co::Keyboard::RightAlt;

        default:    return co::Keyboard::None;
    }
}

co::Keyboard mapCsiTildeKey(std::uint32_t num) noexcept {
    switch (num) {
        case 1:  return co::Keyboard::Home;
        case 2:  return co::Keyboard::Insert;
        case 3:  return co::Keyboard::Delete;
        case 4:  return co::Keyboard::End;
        case 5:  return co::Keyboard::PageUp;
        case 6:  return co::Keyboard::PageDown;
        case 7:  return co::Keyboard::Home;
        case 8:  return co::Keyboard::End;
        case 11: return co::Keyboard::F1;
        case 12: return co::Keyboard::F2;
        case 13: return co::Keyboard::F3;
        case 14: return co::Keyboard::F4;
        case 15: return co::Keyboard::F5;
        case 17: return co::Keyboard::F6;
        case 18: return co::Keyboard::F7;
        case 19: return co::Keyboard::F8;
        case 20: return co::Keyboard::F9;
        case 21: return co::Keyboard::F10;
        case 23: return co::Keyboard::F11;
        case 24: return co::Keyboard::F12;
        default: return co::Keyboard::None;
    }
}

co::Keyboard mapX11KeySym(unsigned long sym) noexcept {
    if (sym >= 0x0061 && sym <= 0x007A) {
        return static_cast<co::Keyboard>(sym - 32u);
    }
    if (sym >= 0x0041 && sym <= 0x005A) {
        return static_cast<co::Keyboard>(sym);
    }
    if (sym >= 0x0030 && sym <= 0x0039) {
        return static_cast<co::Keyboard>(sym);
    }
    switch (sym) {
        case 0x0020: return co::Keyboard::Space;
        case 0xFF08: return co::Keyboard::Backspace;
        case 0xFF09: return co::Keyboard::Tab;
        case 0xFF0D: return co::Keyboard::Enter;
        case 0xFF13: return co::Keyboard::Pause;
        case 0xFF1B: return co::Keyboard::Escape;
        case 0xFF50: return co::Keyboard::Home;
        case 0xFF51: return co::Keyboard::Left;
        case 0xFF52: return co::Keyboard::Up;
        case 0xFF53: return co::Keyboard::Right;
        case 0xFF54: return co::Keyboard::Down;
        case 0xFF55: return co::Keyboard::PageUp;
        case 0xFF56: return co::Keyboard::PageDown;
        case 0xFF57: return co::Keyboard::End;
        case 0xFF63: return co::Keyboard::Insert;
        case 0xFF8D: return co::Keyboard::Enter;
        case 0xFFAA: return co::Keyboard::Multiply;
        case 0xFFAB: return co::Keyboard::Add;
        case 0xFFAD: return co::Keyboard::Subtract;
        case 0xFFAE: return co::Keyboard::Decimal;
        case 0xFFAF: return co::Keyboard::Divide;
        case 0xFFB0: return co::Keyboard::Numpad0;
        case 0xFFB1: return co::Keyboard::Numpad1;
        case 0xFFB2: return co::Keyboard::Numpad2;
        case 0xFFB3: return co::Keyboard::Numpad3;
        case 0xFFB4: return co::Keyboard::Numpad4;
        case 0xFFB5: return co::Keyboard::Numpad5;
        case 0xFFB6: return co::Keyboard::Numpad6;
        case 0xFFB7: return co::Keyboard::Numpad7;
        case 0xFFB8: return co::Keyboard::Numpad8;
        case 0xFFB9: return co::Keyboard::Numpad9;
        case 0xFFBE: return co::Keyboard::F1;
        case 0xFFBF: return co::Keyboard::F2;
        case 0xFFC0: return co::Keyboard::F3;
        case 0xFFC1: return co::Keyboard::F4;
        case 0xFFC2: return co::Keyboard::F5;
        case 0xFFC3: return co::Keyboard::F6;
        case 0xFFC4: return co::Keyboard::F7;
        case 0xFFC5: return co::Keyboard::F8;
        case 0xFFC6: return co::Keyboard::F9;
        case 0xFFC7: return co::Keyboard::F10;
        case 0xFFC8: return co::Keyboard::F11;
        case 0xFFC9: return co::Keyboard::F12;
        case 0xFFE1: return co::Keyboard::LeftShift;
        case 0xFFE2: return co::Keyboard::RightShift;
        case 0xFFE3: return co::Keyboard::LeftControl;
        case 0xFFE4: return co::Keyboard::RightControl;
        case 0xFFE5: return co::Keyboard::CapsLock;
        case 0xFFE9: return co::Keyboard::LeftAlt;
        case 0xFFEA: return co::Keyboard::RightAlt;
        case 0xFFFF: return co::Keyboard::Delete;
        default:     return co::Keyboard::None;
    }
}

// Strict-aliasing-safe dlsym loader (avoids -Wpedantic void* -> fn ptr warnings)
template <typename FnPtr>
FnPtr loadSymbol(void* lib, const char* name) noexcept {
    FnPtr fn = nullptr;
    if (lib != nullptr) {
        void* raw = ::dlsym(lib, name);
        if (raw != nullptr) {
            std::memcpy(&fn, &raw, sizeof(FnPtr));
        }
    }
    return fn;
}

// Dynamic X11 function table (zero Xlib.h includes, avoiding Status/None macros)
struct X11Api {
    using XOpenDisplayFn       = void* (*)(const char*);
    using XCloseDisplayFn      = int (*)(void*);
    using XDefaultScreenFn     = int (*)(void*);
    using XDisplayWidthFn      = int (*)(void*, int);
    using XDisplayHeightFn     = int (*)(void*, int);
    using XGetInputFocusFn     = int (*)(void*, unsigned long*, int*);
    using XQueryPointerFn      = int (*)(void*, unsigned long, unsigned long*, unsigned long*,
                                         int*, int*, int*, int*, unsigned int*);
    using XQueryKeymapFn       = int (*)(void*, char[32]);
    using XDisplayKeycodesFn   = int (*)(void*, int*, int*);
    using XkbKeycodeToKeysymFn = unsigned long (*)(void*, unsigned char, int, int);
    using XKeycodeToKeysymFn   = unsigned long (*)(void*, unsigned char, int);
    using XGetGeometryFn       = int (*)(void*, unsigned long, unsigned long*, int*, int*,
                                         unsigned int*, unsigned int*, unsigned int*, unsigned int*);

    XOpenDisplayFn       openDisplay       = nullptr;
    XCloseDisplayFn      closeDisplay      = nullptr;
    XDefaultScreenFn     defaultScreen     = nullptr;
    XDisplayWidthFn      displayWidth      = nullptr;
    XDisplayHeightFn     displayHeight     = nullptr;
    XGetInputFocusFn     getInputFocus     = nullptr;
    XQueryPointerFn      queryPointer      = nullptr;
    XQueryKeymapFn       queryKeymap       = nullptr;
    XDisplayKeycodesFn   displayKeycodes   = nullptr;
    XkbKeycodeToKeysymFn xkbKeycodeToKeysym = nullptr;
    XKeycodeToKeysymFn   keycodeToKeysym   = nullptr;
    XGetGeometryFn       getGeometry       = nullptr;

    static X11Api load(void* lib) noexcept {
        X11Api api{};
        if (lib == nullptr) {
            return api;
        }
        api.openDisplay        = loadSymbol<XOpenDisplayFn>(lib, "XOpenDisplay");
        api.closeDisplay       = loadSymbol<XCloseDisplayFn>(lib, "XCloseDisplay");
        api.defaultScreen      = loadSymbol<XDefaultScreenFn>(lib, "XDefaultScreen");
        api.displayWidth       = loadSymbol<XDisplayWidthFn>(lib, "XDisplayWidth");
        api.displayHeight      = loadSymbol<XDisplayHeightFn>(lib, "XDisplayHeight");
        api.getInputFocus      = loadSymbol<XGetInputFocusFn>(lib, "XGetInputFocus");
        api.queryPointer       = loadSymbol<XQueryPointerFn>(lib, "XQueryPointer");
        api.queryKeymap        = loadSymbol<XQueryKeymapFn>(lib, "XQueryKeymap");
        api.displayKeycodes    = loadSymbol<XDisplayKeycodesFn>(lib, "XDisplayKeycodes");
        api.xkbKeycodeToKeysym = loadSymbol<XkbKeycodeToKeysymFn>(lib, "XkbKeycodeToKeysym");
        api.keycodeToKeysym    = loadSymbol<XKeycodeToKeysymFn>(lib, "XKeycodeToKeysym");
        api.getGeometry        = loadSymbol<XGetGeometryFn>(lib, "XGetGeometry");
        return api;
    }
};

bool ensureX11Connection(co::PRIVATE_DETAILS::native_handle* h) noexcept {
    if (h->x11Display != nullptr) {
        return true;
    }
    if (h->x11Tried) {
        return false;
    }
    h->x11Tried = true;

    const char* displayEnv = std::getenv("DISPLAY");
    if (displayEnv == nullptr || displayEnv[0] == '\0') {
        return false;
    }

    h->x11Lib = ::dlopen("libX11.so.6", RTLD_LAZY);
    if (h->x11Lib == nullptr) {
        return false;
    }

    const X11Api api = X11Api::load(h->x11Lib);
    if (api.openDisplay == nullptr || api.closeDisplay == nullptr) {
        ::dlclose(h->x11Lib);
        h->x11Lib = nullptr;
        return false;
    }

    h->x11Display = api.openDisplay(nullptr);
    if (h->x11Display == nullptr) {
        ::dlclose(h->x11Lib);
        h->x11Lib = nullptr;
        return false;
    }
    return true;
}

bool readDrmConnectorMode(const char* connectorDir, std::uint32_t& outW, std::uint32_t& outH) noexcept {
    char path[512];
    int n = std::snprintf(path, sizeof(path), "%s/status", connectorDir);
    if (n <= 0 || static_cast<std::size_t>(n) >= sizeof(path)) {
        return false;
    }

    int sfd = ::open(path, O_RDONLY);
    if (sfd < 0) {
        return false;
    }
    char statusBuf[32]{};
    const ssize_t sRead = ::read(sfd, statusBuf, sizeof(statusBuf) - 1);
    ::close(sfd);
    if (sRead <= 0 || std::strncmp(statusBuf, "connected", 9) != 0) {
        return false;
    }

    n = std::snprintf(path, sizeof(path), "%s/modes", connectorDir);
    if (n <= 0 || static_cast<std::size_t>(n) >= sizeof(path)) {
        return false;
    }
    int mfd = ::open(path, O_RDONLY);
    if (mfd < 0) {
        return false;
    }
    char modeBuf[64]{};
    const ssize_t mRead = ::read(mfd, modeBuf, sizeof(modeBuf) - 1);
    ::close(mfd);
    if (mRead <= 0) {
        return false;
    }

    unsigned int w = 0;
    unsigned int h = 0;
    if (std::sscanf(modeBuf, "%ux%u", &w, &h) == 2 && w > 0 && h > 0) {
        outW = static_cast<std::uint32_t>(w);
        outH = static_cast<std::uint32_t>(h);
        return true;
    }
    return false;
}

} // namespace

namespace co::PRIVATE_DETAILS {

native_handle::native_handle() {
    // Open controlling terminal independently for input (non-blocking) and output (blocking)
    // so O_NONBLOCK on input never causes partial/EAGAIN writes during large frame flushes.
    inFd = ::open("/dev/tty", O_RDONLY | O_NONBLOCK);
    if (inFd >= 0) {
        ownsInFd = true;
    } else {
        inFd = STDIN_FILENO;
        ownsInFd = false;
    }

    outFd = ::open("/dev/tty", O_WRONLY);
    if (outFd >= 0) {
        ownsOutFd = true;
    } else {
        outFd = STDOUT_FILENO;
        ownsOutFd = false;
    }

    if (::isatty(inFd) && ::tcgetattr(inFd, &originalTermios) == 0) {
        hasOriginalTermios = true;
    }

    queryTermSize(this);
}

native_handle::~native_handle() noexcept {
    // Restore terminal modes in reverse activation order
    if (outFd >= 0) {
        if (kittyRequested) {
            writeLiteral(outFd, "\x1b[<u");
        }
        if (focusEnabled) {
            writeLiteral(outFd, "\x1b[?1004l");
        }
        if (mouseEnabled) {
            writeLiteral(outFd, "\x1b[?1006l\x1b[?1003l");
        }
        if (cursorHidden) {
            writeLiteral(outFd, "\x1b[?25h");
        }
        if (altScreenActive || cursorHidden || mouseEnabled || focusEnabled || kittyRequested) {
            writeLiteral(outFd, "\x1b[0m");
        }
        if (altScreenActive) {
            writeLiteral(outFd, "\x1b[?1049l");
        }
    }

    if (hasOriginalTermios && inFd >= 0) {
        ::tcsetattr(inFd, TCSAFLUSH, &originalTermios);
    }

    if (hasPrevSigwinch) {
        ::sigaction(SIGWINCH, &prevSigwinch, nullptr);
    }

    if (x11Display != nullptr && x11Lib != nullptr) {
        const X11Api api = X11Api::load(x11Lib);
        if (api.closeDisplay != nullptr) {
            api.closeDisplay(x11Display);
        }
        x11Display = nullptr;
    }
    if (x11Lib != nullptr) {
        ::dlclose(x11Lib);
        x11Lib = nullptr;
    }

    if (ownsInFd && inFd >= 0) {
        ::close(inFd);
    }
    if (ownsOutFd && outFd >= 0) {
        ::close(outFd);
    }
    inFd = -1;
    outFd = -1;

    delete[] prevBuffer;
    prevBuffer = nullptr;
    prevBufferCells = 0;

    delete[] outBuf;
    outBuf = nullptr;
    outBufCapacity = 0;
}

} // namespace co::PRIVATE_DETAILS

namespace co::Status {

Resolution getDimensions() noexcept {
    Resolution temp{};

    // 1. Query DRM sysfs first (accurate physical monitor resolution on Wayland,
    //    multi-monitor X11, and Linux consoles without external library dependencies).
    //    Prefer built-in laptop panels (eDP/LVDS) if multiple monitors are connected.
    DIR* dir = ::opendir("/sys/class/drm");
    if (dir != nullptr) {
        std::uint32_t fallbackW = 0;
        std::uint32_t fallbackH = 0;
        bool foundPanel = false;

        struct dirent* entry = nullptr;
        while ((entry = ::readdir(dir)) != nullptr) {
            if (std::strncmp(entry->d_name, "card", 4) != 0 ||
                std::strchr(entry->d_name, '-') == nullptr) {
                continue;
            }
            char connectorPath[512];
            const int n = std::snprintf(connectorPath, sizeof(connectorPath),
                                        "/sys/class/drm/%s", entry->d_name);
            if (n <= 0 || static_cast<std::size_t>(n) >= sizeof(connectorPath)) {
                continue;
            }
            std::uint32_t w = 0;
            std::uint32_t h = 0;
            if (readDrmConnectorMode(connectorPath, w, h)) {
                if (std::strstr(entry->d_name, "eDP") != nullptr ||
                    std::strstr(entry->d_name, "LVDS") != nullptr) {
                    temp.width = w;
                    temp.height = h;
                    foundPanel = true;
                    break;
                }
                if (fallbackW == 0 && fallbackH == 0) {
                    fallbackW = w;
                    fallbackH = h;
                }
            }
        }
        ::closedir(dir);

        if (foundPanel) {
            return temp;
        }
        if (fallbackW > 0 && fallbackH > 0) {
            temp.width = fallbackW;
            temp.height = fallbackH;
            return temp;
        }
    }

    // 2. Fallback: dynamically query X11 display dimensions (handles WSLg, VMs, XWayland)
    const char* displayEnv = std::getenv("DISPLAY");
    if (displayEnv != nullptr && displayEnv[0] != '\0') {
        void* lib = ::dlopen("libX11.so.6", RTLD_LAZY);
        if (lib != nullptr) {
            const X11Api api = X11Api::load(lib);
            if (api.openDisplay && api.closeDisplay && api.defaultScreen &&
                api.displayWidth && api.displayHeight) {
                void* dpy = api.openDisplay(nullptr);
                if (dpy != nullptr) {
                    const int scr = api.defaultScreen(dpy);
                    const int w = api.displayWidth(dpy, scr);
                    const int h = api.displayHeight(dpy, scr);
                    api.closeDisplay(dpy);
                    if (w > 0 && h > 0) {
                        temp.width = static_cast<std::uint32_t>(w);
                        temp.height = static_cast<std::uint32_t>(h);
                        ::dlclose(lib);
                        return temp;
                    }
                }
            }
            ::dlclose(lib);
        }
    }

    // 3. Final fallback: Linux framebuffer device (/dev/fb0)
    const int fb = ::open("/dev/fb0", O_RDONLY);
    if (fb >= 0) {
        struct fb_var_screeninfo vinfo{};
        if (::ioctl(fb, FBIOGET_VSCREENINFO, &vinfo) == 0 && vinfo.xres > 0 && vinfo.yres > 0) {
            temp.width = vinfo.xres;
            temp.height = vinfo.yres;
        }
        ::close(fb);
    }

    return temp;
}

} // namespace co::Status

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
        hconsole->prevBuffer = new (std::nothrow) co::cell[totalCells]{};
        hconsole->prevBufferCells = (hconsole->prevBuffer != nullptr) ? totalCells : 0u;
        ensureOutCapacity(hconsole, totalCells * 16u + 64u);
    }

    // Switch stdin/tty to raw non-canonical mode (disables line buffering, echo, and ISIG)
    if (hconsole->hasOriginalTermios) {
        struct termios raw = hconsole->originalTermios;
        raw.c_iflag &= ~static_cast<tcflag_t>(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
        raw.c_oflag &= ~static_cast<tcflag_t>(OPOST);
        raw.c_cflag |= static_cast<tcflag_t>(CS8);
        raw.c_lflag &= ~static_cast<tcflag_t>(ECHO | ICANON | IEXTEN | ISIG);
        raw.c_cc[VMIN]  = 0;
        raw.c_cc[VTIME] = 0;
        ::tcsetattr(hconsole->inFd, TCSAFLUSH, &raw);
    }

    // Install SIGWINCH handler so terminal resizes trigger clean redraws
    struct sigaction sa{};
    sa.sa_handler = sigwinchHandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    if (::sigaction(SIGWINCH, &sa, &hconsole->prevSigwinch) == 0) {
        hconsole->hasPrevSigwinch = true;
    }

    if (hconsole->outFd >= 0 && ::isatty(hconsole->outFd) && !envEquals("TERM", "dumb")) {
        // Alternate screen buffer + hide cursor
        writeLiteral(hconsole->outFd, "\x1b[?1049h\x1b[?25l");
        hconsole->altScreenActive = true;
        hconsole->cursorHidden = true;

        // Enable any-event mouse tracking + SGR extended coordinates
        writeLiteral(hconsole->outFd, "\x1b[?1003h\x1b[?1006h");
        hconsole->mouseEnabled = true;

        // Enable focus-in / focus-out notifications (\x1b[I and \x1b[O)
        writeLiteral(hconsole->outFd, "\x1b[?1004h");
        hconsole->focusEnabled = true;

        // Attempt to resize terminal window to requested dimensions (xterm CSI 8;h;wt)
        if (ScreenWidth > 0 && ScreenHeight > 0) {
            char resizeSeq[64];
            const int n = std::snprintf(resizeSeq, sizeof(resizeSeq),
                                        "\x1b[8;%u;%ut", ScreenHeight, ScreenWidth);
            if (n > 0) {
                writeAll(hconsole->outFd, resizeSeq, static_cast<std::size_t>(n));
            }
        }

        // Request Kitty keyboard protocol (disambiguate + event types + all keys)
        // and query support (\x1b[?u). Unsupported terminals stay in legacy mode.
        if (!envEquals("TERM", "linux")) {
            writeLiteral(hconsole->outFd, "\x1b[>11u\x1b[?u");
            hconsole->kittyRequested = true;
        }

        writeLiteral(hconsole->outFd, "\x1b[2J\x1b[H");
        if (titlebar.buffer != nullptr) {
            writeOscTitle(hconsole->outFd, titlebar);
        }
    }

    queryTermSize(hconsole);
    hconsole->fullRedraw = true;

    ThreadData.Frames_Rec.store(0, std::memory_order_relaxed);
    ThreadData.record_mode.store(static_cast<co::Status::RecordingState>(0), std::memory_order_relaxed);
    ThreadData.target_fps.store(120.0f, std::memory_order_relaxed);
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

        // 1. Reset per-frame edge states and poll terminal input stream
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

        // 3. Draw to terminal screen buffer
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

    const float targetFps  = ThreadData.target_fps.load(std::memory_order_relaxed);
    const float currentFps = ThreadData.current_fps.load(std::memory_order_relaxed);

    dump.width           = ScreenWidth;
    dump.height          = ScreenHeight;
    dump.target_fps      = static_cast<std::uint32_t>(targetFps > 0.0f ? targetFps : 0.0f);
    dump.current_fps     = static_cast<std::uint32_t>(currentFps > 0.0f ? currentFps : 0.0f);
    dump.instatenous_fps = static_cast<std::uint32_t>(currentFps > 0.0f ? (1.0f / currentFps) : 0.0f);
    dump.mouse           = mouse;
    dump.rec             = ThreadData.record_mode.load(std::memory_order_relaxed);
    return dump;
}

// PRIVATE AFFAIRS

void FrameBuffer::poll_keys() noexcept {
    // On Linux, unprivileged global key polling requires X11 (or XWayland).
    // When X11 is unavailable (pure Wayland / raw TTY), use poll_events() instead.
    if (hconsole == nullptr || !ensureX11Connection(hconsole)) {
        return;
    }

    const X11Api api = X11Api::load(hconsole->x11Lib);
    if (!api.queryKeymap || !api.displayKeycodes ||
        (!api.xkbKeycodeToKeysym && !api.keycodeToKeysym)) {
        return;
    }

    char xKeys[32]{};
    api.queryKeymap(hconsole->x11Display, xKeys);

    int minKc = 0;
    int maxKc = 0;
    api.displayKeycodes(hconsole->x11Display, &minKc, &maxKc);
    if (minKc < 0)   minKc = 0;
    if (maxKc > 255) maxKc = 255;

    std::uint64_t newKeyState[4]{};

    for (int kc = minKc; kc <= maxKc; ++kc) {
        if ((xKeys[kc >> 3] & (1 << (kc & 7))) == 0) {
            continue;
        }
        const unsigned char keycode = static_cast<unsigned char>(kc);
        const unsigned long sym = api.xkbKeycodeToKeysym
            ? api.xkbKeycodeToKeysym(hconsole->x11Display, keycode, 0, 0)
            : api.keycodeToKeysym(hconsole->x11Display, keycode, 0);

        const co::Keyboard vk = mapX11KeySym(sym);
        if (vk != co::Keyboard::None) {
            setKeyBit(newKeyState, vk);
        }
    }

    if (testKeyBit(newKeyState, co::Keyboard::LeftShift) ||
        testKeyBit(newKeyState, co::Keyboard::RightShift)) {
        setKeyBit(newKeyState, co::Keyboard::Shift);
    }
    if (testKeyBit(newKeyState, co::Keyboard::LeftControl) ||
        testKeyBit(newKeyState, co::Keyboard::RightControl)) {
        setKeyBit(newKeyState, co::Keyboard::Control);
    }
    if (testKeyBit(newKeyState, co::Keyboard::LeftAlt) ||
        testKeyBit(newKeyState, co::Keyboard::RightAlt)) {
        setKeyBit(newKeyState, co::Keyboard::Alt);
    }

    // Include mouse button bits (matches Win32 GetAsyncKeyState VK_*BUTTON)
    if (api.getInputFocus && api.queryPointer) {
        unsigned long focusWin = 0;
        int revertTo = 0;
        api.getInputFocus(hconsole->x11Display, &focusWin, &revertTo);
        if (focusWin != 0 && focusWin != 1) { // exclude None (0) and PointerRoot (1)
            unsigned long root = 0, child = 0;
            int rx = 0, ry = 0, wx = 0, wy = 0;
            unsigned int mask = 0;
            if (api.queryPointer(hconsole->x11Display, focusWin, &root, &child,
                                 &rx, &ry, &wx, &wy, &mask)) {
                if (mask & (1u << 8))  setKeyBit(newKeyState, co::Keyboard::MouseLeft);
                if (mask & (1u << 9))  setKeyBit(newKeyState, co::Keyboard::MouseMiddle);
                if (mask & (1u << 10)) setKeyBit(newKeyState, co::Keyboard::MouseRight);
            }
        }
    }

    for (std::size_t i = 0; i < 4; ++i) {
        keys_pressed[i]  = newKeyState[i] & ~keys_held[i];
        keys_released[i] = ~newKeyState[i] & keys_held[i];
        keys_held[i]     = newKeyState[i];
    }
}

void FrameBuffer::poll_mouse() noexcept {
    // Direct pixel-to-cell cursor query via X11 (matches Win32 GetCursorPos + ScreenToClient).
    // On pure Wayland or raw TTY, poll_events() receives SGR mouse events directly over stdin/tty.
    if (hconsole == nullptr || ScreenWidth == 0 || ScreenHeight == 0 || !ensureX11Connection(hconsole)) {
        return;
    }

    const X11Api api = X11Api::load(hconsole->x11Lib);
    if (!api.getInputFocus || !api.queryPointer || !api.getGeometry) {
        return;
    }

    unsigned long focusWin = 0;
    int revertTo = 0;
    api.getInputFocus(hconsole->x11Display, &focusWin, &revertTo);
    if (focusWin == 0 || focusWin == 1) {
        return;
    }

    unsigned long root = 0;
    unsigned long child = 0;
    int rx = 0, ry = 0, wx = 0, wy = 0;
    unsigned int btnState = 0;
    if (!api.queryPointer(hconsole->x11Display, focusWin, &root, &child,
                          &rx, &ry, &wx, &wy, &btnState)) {
        return;
    }

    int gx = 0, gy = 0;
    unsigned int gw = 0, gh = 0, bw = 0, depth = 0;
    if (!api.getGeometry(hconsole->x11Display, focusWin, &root, &gx, &gy, &gw, &gh, &bw, &depth)) {
        return;
    }

    std::uint32_t cellPxW = 0;
    std::uint32_t cellPxH = 0;
    struct winsize ws{};
    if (::ioctl(hconsole->outFd, TIOCGWINSZ, &ws) == 0 &&
        ws.ws_col > 0 && ws.ws_row > 0 && ws.ws_xpixel > 0 && ws.ws_ypixel > 0) {
        cellPxW = static_cast<std::uint32_t>(ws.ws_xpixel / ws.ws_col);
        cellPxH = static_cast<std::uint32_t>(ws.ws_ypixel / ws.ws_row);
    } else if (gw > 0 && gh > 0) {
        cellPxW = gw / ScreenWidth;
        cellPxH = gh / ScreenHeight;
    }

    if (cellPxW == 0 || cellPxH == 0) {
        return;
    }

    std::uint16_t cellX = static_cast<std::uint16_t>(wx < 0 ? 0 : static_cast<std::uint32_t>(wx) / cellPxW);
    std::uint16_t cellY = static_cast<std::uint16_t>(wy < 0 ? 0 : static_cast<std::uint32_t>(wy) / cellPxH);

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

    // X11 core mask: Button1Mask (Left) = 1<<8, Button2Mask (Middle) = 1<<9, Button3Mask (Right) = 1<<10
    std::uint8_t btnMask = 0;
    if (btnState & (1u << 8))  btnMask |= static_cast<std::uint8_t>(co::MouseButton::Left);
    if (btnState & (1u << 10)) btnMask |= static_cast<std::uint8_t>(co::MouseButton::Right);
    if (btnState & (1u << 9))  btnMask |= static_cast<std::uint8_t>(co::MouseButton::Middle);
    mouse.buttons = static_cast<co::MouseButton>(btnMask);
}

void FrameBuffer::poll_events() noexcept {
    if (hconsole == nullptr || hconsole->inFd < 0) {
        return;
    }

    // 1. Handle terminal resize events (SIGWINCH)
    if (g_sigwinchRaised != 0) {
        g_sigwinchRaised = 0;
        queryTermSize(hconsole);
        if (hconsole->outFd >= 0 && hconsole->altScreenActive) {
            writeLiteral(hconsole->outFd, "\x1b[2J\x1b[H");
        }
        hconsole->fullRedraw = true;
    }

    // 2. Snapshot and clear legacy keys held from the previous frame so legacy
    //    ANSI terminals (which emit no key-up events) never leave stuck keys.
    std::uint64_t prevLegacyHeld[4]{};
    for (std::size_t i = 0; i < 4; ++i) {
        prevLegacyHeld[i] = hconsole->legacyKeysHeld[i];
        keys_held[i] &= ~prevLegacyHeld[i];
        hconsole->legacyKeysHeld[i] = 0;
    }

    // 3. Drain all currently available bytes without blocking (even on STDIN fallback)
    while (hconsole->inputLen < sizeof(hconsole->inputBuf)) {
        if (!hconsole->ownsInFd) {
            struct pollfd pfd{};
            pfd.fd = hconsole->inFd;
            pfd.events = POLLIN;
            const int ready = ::poll(&pfd, 1, 0);
            if (ready <= 0 || (pfd.revents & POLLIN) == 0) {
                break;
            }
        }
        const ssize_t n = ::read(
            hconsole->inFd,
            hconsole->inputBuf + hconsole->inputLen,
            sizeof(hconsole->inputBuf) - hconsole->inputLen
        );
        if (n > 0) {
            hconsole->inputLen += static_cast<std::size_t>(n);
        } else if (n == -1 && errno == EINTR) {
            continue;
        } else {
            break; // EAGAIN / EWOULDBLOCK / EOF
        }
    }

    const std::uint64_t nowNs = monotonicNowNs();
    constexpr std::uint64_t kEscTimeoutNs = 15'000'000ULL;    // 15 ms disambiguation
    constexpr std::uint64_t kDoubleClickNs = 400'000'000ULL;  // 400 ms double-click window

    auto emitKey = [&](co::Keyboard key, int eventType, bool isKitty) {
        recordKeyEvent(hconsole, keys_pressed, keys_held, keys_released,
                       prevLegacyHeld, key, eventType, isKitty);
    };

    auto applyLegacyMods = [&](std::uint32_t modParam) {
        // CSI modifier parameter is (1 + bitfield): Shift=1, Alt=2, Ctrl=4
        if (modParam <= 1) {
            return;
        }
        const std::uint32_t bits = modParam - 1u;
        if (bits & 1u) emitKey(co::Keyboard::Shift,   1, false);
        if (bits & 2u) emitKey(co::Keyboard::Alt,     1, false);
        if (bits & 4u) emitKey(co::Keyboard::Control, 1, false);
    };

    std::size_t pos = 0;
    const char* buf = hconsole->inputBuf;
    const std::size_t len = hconsole->inputLen;

    while (pos < len) {
        const unsigned char ch = static_cast<unsigned char>(buf[pos]);

        if (ch == 0x1B) { // ESC
            if (pos + 1 == len) {
                // Lone ESC at tail: wait briefly in case it's the start of a split sequence
                if (!hconsole->hasPendingEsc) {
                    hconsole->hasPendingEsc = true;
                    hconsole->pendingEscTimeNs = nowNs;
                    break;
                }
                if ((nowNs - hconsole->pendingEscTimeNs) < kEscTimeoutNs) {
                    break;
                }
                hconsole->hasPendingEsc = false;
                emitKey(co::Keyboard::Escape, 1, false);
                ++pos;
                continue;
            }

            hconsole->hasPendingEsc = false;
            const unsigned char next = static_cast<unsigned char>(buf[pos + 1]);

            if (next == '[') { // CSI sequence: \x1b[ <params> <final 0x40..0x7E>
                std::size_t end = pos + 2;
                while (end < len) {
                    const unsigned char c = static_cast<unsigned char>(buf[end]);
                    if (c >= 0x40 && c <= 0x7E) {
                        break;
                    }
                    ++end;
                }
                if (end == len) {
                    // Malformed runaway sequence guard
                    if ((end - pos) >= 64) {
                        emitKey(co::Keyboard::Escape, 1, false);
                        ++pos;
                        continue;
                    }
                    break; // Incomplete CSI sequence; wait for remaining bytes
                }

                const char* paramStart = buf + pos + 2;
                const std::size_t paramLen = end - (pos + 2);
                const char finalByte = buf[end];

                // Focus reporting: \x1b[I (focus in) and \x1b[O (focus out)
                if (paramLen == 0 && finalByte == 'I') {
                    hconsole->focused = true;
                } else if (paramLen == 0 && finalByte == 'O') {
                    hconsole->focused = false;
                    for (std::size_t k = 0; k < 4; ++k) {
                        keys_released[k] |= keys_held[k] | prevLegacyHeld[k];
                        keys_held[k]      = 0;
                        keys_pressed[k]   = 0;
                        prevLegacyHeld[k] = 0;
                        hconsole->legacyKeysHeld[k] = 0;
                    }
                    mouse.buttons = co::MouseButton::None;
                }
                // SGR extended mouse reporting: \x1b[<Cb;Cx;Cy[Mm]
                else if (paramLen > 0 && paramStart[0] == '<' && (finalByte == 'M' || finalByte == 'm')) {
                    const CsiParams p = parseCsiParams(paramStart + 1, paramLen - 1);
                    if (p.count >= 3 && ScreenWidth > 0 && ScreenHeight > 0) {
                        const std::uint32_t cb = p.val[0];
                        std::uint16_t newX = (p.val[1] > 0) ? static_cast<std::uint16_t>(p.val[1] - 1) : 0;
                        std::uint16_t newY = (p.val[2] > 0) ? static_cast<std::uint16_t>(p.val[2] - 1) : 0;
                        if (newX >= ScreenWidth)  newX = static_cast<std::uint16_t>(ScreenWidth - 1);
                        if (newY >= ScreenHeight) newY = static_cast<std::uint16_t>(ScreenHeight - 1);

                        mouse.deltaX  = newX - mouse.x;
                        mouse.deltaY  = newY - mouse.y;
                        mouse.isMoved = (mouse.deltaX != 0 || mouse.deltaY != 0);
                        mouse.x       = newX;
                        mouse.y       = newY;

                        const bool isRelease = (finalByte == 'm');
                        const bool isMotion  = (cb & 32u) != 0;
                        const bool isWheel   = (cb & 64u) != 0;
                        const bool isExtra   = (cb & 128u) != 0;
                        const std::uint32_t btnCode = cb & 3u;

                        if (isWheel) {
                            if (btnCode == 0)      mouse.scrollY += 1.0f;
                            else if (btnCode == 1) mouse.scrollY -= 1.0f;
                            else if (btnCode == 2) mouse.scrollX -= 1.0f;
                            else if (btnCode == 3) mouse.scrollX += 1.0f;
                        } else {
                            co::MouseButton target = co::MouseButton::None;
                            if (isExtra) {
                                if (btnCode == 0)      target = co::MouseButton::Button4;
                                else if (btnCode == 1) target = co::MouseButton::Button5;
                            } else {
                                if (btnCode == 0)      target = co::MouseButton::Left;
                                else if (btnCode == 1) target = co::MouseButton::Middle;
                                else if (btnCode == 2) target = co::MouseButton::Right;
                            }

                            std::uint8_t curMask = static_cast<std::uint8_t>(mouse.buttons);
                            const std::uint8_t tMask = static_cast<std::uint8_t>(target);
                            if (isRelease) {
                                curMask &= static_cast<std::uint8_t>(~tMask);
                            } else if (tMask != 0) {
                                curMask |= tMask;
                                if (!isMotion) {
                                    if (target == hconsole->lastClickBtn &&
                                        newX == hconsole->lastClickX &&
                                        newY == hconsole->lastClickY &&
                                        (nowNs - hconsole->lastClickTimeNs) <= kDoubleClickNs) {
                                        mouse.isDoubleClick = true;
                                        hconsole->lastClickTimeNs = 0;
                                    } else {
                                        hconsole->lastClickBtn = target;
                                        hconsole->lastClickX = newX;
                                        hconsole->lastClickY = newY;
                                        hconsole->lastClickTimeNs = nowNs;
                                    }
                                }
                            }
                            mouse.buttons = static_cast<co::MouseButton>(curMask);
                        }
                    }
                }
                // Kitty keyboard protocol query response: \x1b[?<flags>u
                else if (paramLen > 0 && paramStart[0] == '?' && finalByte == 'u') {
                    const CsiParams p = parseCsiParams(paramStart + 1, paramLen - 1);
                    if (p.count >= 1 && p.val[0] != 0) {
                        hconsole->kittyKbdActive = true;
                    }
                }
                // Kitty keyboard protocol key event: \x1b[<code>[; <mods>[:<event>]] u
                else if (finalByte == 'u' && paramLen > 0 && paramStart[0] != '?' && paramStart[0] != '>') {
                    hconsole->kittyKbdActive = true;
                    const CsiParams p = parseCsiParams(paramStart, paramLen);
                    if (p.count >= 1) {
                        const co::Keyboard key = mapUnicodeOrKittyKey(p.val[0]);
                        const int eventType = (p.count >= 2 && p.hasSub1[1])
                            ? static_cast<int>(p.sub1[1]) : 1;
                        emitKey(key, eventType, true);
                    }
                }
                // Shift+Tab: \x1b[Z
                else if (finalByte == 'Z') {
                    emitKey(co::Keyboard::Shift, 1, false);
                    emitKey(co::Keyboard::Tab,   1, false);
                }
                // Arrow / Home / End / F1-F4 keys (with optional Kitty event type)
                else if (finalByte == 'A' || finalByte == 'B' || finalByte == 'C' ||
                         finalByte == 'D' || finalByte == 'H' || finalByte == 'F' ||
                         finalByte == 'P' || finalByte == 'Q' || finalByte == 'R' ||
                         finalByte == 'S') {
                    const CsiParams p = parseCsiParams(paramStart, paramLen);
                    const bool isKitty = (p.count >= 2 && p.hasSub1[1]);
                    const int eventType = isKitty ? static_cast<int>(p.sub1[1]) : 1;
                    if (isKitty) {
                        hconsole->kittyKbdActive = true;
                    }

                    co::Keyboard key = co::Keyboard::None;
                    switch (finalByte) {
                        case 'A': key = co::Keyboard::Up;    break;
                        case 'B': key = co::Keyboard::Down;  break;
                        case 'C': key = co::Keyboard::Right; break;
                        case 'D': key = co::Keyboard::Left;  break;
                        case 'H': key = co::Keyboard::Home;  break;
                        case 'F': key = co::Keyboard::End;   break;
                        case 'P': key = co::Keyboard::F1;    break;
                        case 'Q': key = co::Keyboard::F2;    break;
                        case 'R': key = co::Keyboard::F3;    break;
                        case 'S': key = co::Keyboard::F4;    break;
                        default: break;
                    }

                    if (!isKitty && p.count >= 2) {
                        applyLegacyMods(p.val[1]);
                    }
                    emitKey(key, eventType, isKitty);
                }
                // Tilde functional keys (\x1b[<num>[;<mods>[:<event>]]~) & xterm modifyOtherKeys
                else if (finalByte == '~') {
                    const CsiParams p = parseCsiParams(paramStart, paramLen);
                    if (p.count >= 3 && p.val[0] == 27) {
                        // xterm modifyOtherKeys: \x1b[27;<mods>;<code>~
                        applyLegacyMods(p.val[1]);
                        emitKey(mapUnicodeOrKittyKey(p.val[2]), 1, false);
                    } else if (p.count >= 1) {
                        const bool isKitty = (p.count >= 2 && p.hasSub1[1]);
                        const int eventType = isKitty ? static_cast<int>(p.sub1[1]) : 1;
                        if (isKitty) {
                            hconsole->kittyKbdActive = true;
                        } else if (p.count >= 2) {
                            applyLegacyMods(p.val[1]);
                        }
                        emitKey(mapCsiTildeKey(p.val[0]), eventType, isKitty);
                    }
                }
                // Any other CSI sequence (e.g. DA response \x1b[?...c) is silently consumed

                pos = end + 1;
                continue;
            }

            if (next == 'O') { // SS3 sequence: \x1bO<char>
                if (pos + 2 == len) {
                    if (!hconsole->hasPendingEsc) {
                        hconsole->hasPendingEsc = true;
                        hconsole->pendingEscTimeNs = nowNs;
                        break;
                    }
                    if ((nowNs - hconsole->pendingEscTimeNs) < kEscTimeoutNs) {
                        break;
                    }
                    hconsole->hasPendingEsc = false;
                    emitKey(co::Keyboard::Alt, 1, false);
                    emitKey(co::Keyboard::O,   1, false);
                    pos += 2;
                    continue;
                }

                const char code = buf[pos + 2];
                co::Keyboard key = co::Keyboard::None;
                switch (code) {
                    case 'A': key = co::Keyboard::Up;    break;
                    case 'B': key = co::Keyboard::Down;  break;
                    case 'C': key = co::Keyboard::Right; break;
                    case 'D': key = co::Keyboard::Left;  break;
                    case 'H': key = co::Keyboard::Home;  break;
                    case 'F': key = co::Keyboard::End;   break;
                    case 'P': key = co::Keyboard::F1;    break;
                    case 'Q': key = co::Keyboard::F2;    break;
                    case 'R': key = co::Keyboard::F3;    break;
                    case 'S': key = co::Keyboard::F4;    break;
                    default: break;
                }
                emitKey(key, 1, false);
                pos += 3;
                continue;
            }

            // Alt + Key combination (\x1b followed by ASCII byte)
            if (next >= 0x20 && next <= 0x7E) {
                emitKey(co::Keyboard::Alt, 1, false);
                if (next >= 'A' && next <= 'Z') {
                    emitKey(co::Keyboard::Shift, 1, false);
                }
                emitKey(mapUnicodeOrKittyKey(next), 1, false);
                pos += 2;
                continue;
            }

            // Unrecognized ESC + control byte: emit Escape and continue
            emitKey(co::Keyboard::Escape, 1, false);
            ++pos;
            continue;
        }

        hconsole->hasPendingEsc = false;

        // Legacy single-byte keys
        if (ch == 0x00) {
            emitKey(co::Keyboard::Control, 1, false);
            emitKey(co::Keyboard::Space,   1, false);
        } else if (ch == 0x08 || ch == 0x7F) {
            emitKey(co::Keyboard::Backspace, 1, false);
        } else if (ch == 0x09) {
            emitKey(co::Keyboard::Tab, 1, false);
        } else if (ch == 0x0D || ch == 0x0A) {
            emitKey(co::Keyboard::Enter, 1, false);
        } else if (ch >= 0x01 && ch <= 0x1A) {
            // Ctrl + A..Z
            emitKey(co::Keyboard::Control, 1, false);
            emitKey(static_cast<co::Keyboard>(ch + 0x40u), 1, false);
        } else if (ch >= 0x20 && ch <= 0x7E) {
            if (ch >= 'A' && ch <= 'Z') {
                emitKey(co::Keyboard::Shift, 1, false);
            }
            emitKey(mapUnicodeOrKittyKey(ch), 1, false);
        }
        // Multibyte UTF-8 bytes (>= 0x80) are safely skipped in legacy key mode

        ++pos;
    }

    // 4. Compact any trailing partial escape sequence to the front of inputBuf
    if (pos < len) {
        const std::size_t remaining = len - pos;
        std::memmove(hconsole->inputBuf, hconsole->inputBuf + pos, remaining);
        hconsole->inputLen = remaining;
    } else {
        hconsole->inputLen = 0;
    }

    // 5. Emit key-release edges for legacy keys that were not re-seen this frame
    for (std::size_t i = 0; i < 4; ++i) {
        keys_released[i] |= (prevLegacyHeld[i] & ~hconsole->legacyKeysHeld[i]);
    }
}

void FrameBuffer::present() noexcept {
    if (buffer == nullptr || hconsole == nullptr || hconsole->outFd < 0 ||
        ScreenWidth == 0 || ScreenHeight == 0) {
        return;
    }

    const std::uint32_t maxW = (hconsole->termCols > 0 && hconsole->termCols < ScreenWidth)
        ? hconsole->termCols : ScreenWidth;
    const std::uint32_t maxH = (hconsole->termRows > 0 && hconsole->termRows < ScreenHeight)
        ? hconsole->termRows : ScreenHeight;

    const bool full = hconsole->fullRedraw || (hconsole->prevBuffer == nullptr);
    std::size_t outLen = 0;

    // Begin synchronized output frame (eliminates tearing/flicker on modern terminals)
    if (!ensureOutCapacity(hconsole, 64)) {
        return;
    }
    std::memcpy(hconsole->outBuf + outLen, "\x1b[?2026h", 8);
    outLen += 8;

    std::uint32_t cursorRow = 0xFFFFFFFFu;
    std::uint32_t cursorCol = 0xFFFFFFFFu;
    short lastFg = -1;
    short lastBg = -1;
    bool hasPrevColor = false;

    for (std::uint32_t y = 0; y < maxH; ++y) {
        const std::size_t rowOffset = static_cast<std::size_t>(y) * static_cast<std::size_t>(ScreenWidth);
        for (std::uint32_t x = 0; x < maxW; ++x) {
            const std::size_t idx = rowOffset + static_cast<std::size_t>(x);
            const co::cell& cur = buffer[idx];

            if (!full) {
                const co::cell& prev = hconsole->prevBuffer[idx];
                if (prev.character == cur.character &&
                    prev.foreground == cur.foreground &&
                    prev.background == cur.background) {
                    continue;
                }
            }

            // Worst-case emit for one cell: CSI row;colH (12) + FG (11) + BG (11) + UTF-8 (4) + end tag (8)
            if (!ensureOutCapacity(hconsole, outLen + 64u)) {
                break;
            }

            if (cursorRow != y || cursorCol != x) {
                hconsole->outBuf[outLen++] = '\x1b';
                hconsole->outBuf[outLen++] = '[';
                outLen += appendUInt(hconsole->outBuf + outLen, y + 1u);
                hconsole->outBuf[outLen++] = ';';
                outLen += appendUInt(hconsole->outBuf + outLen, x + 1u);
                hconsole->outBuf[outLen++] = 'H';
                cursorRow = y;
                cursorCol = x;
            }

            if (!hasPrevColor || lastFg != cur.foreground) {
                appendColorSgr(hconsole->outBuf, outLen, cur.foreground, true);
                lastFg = cur.foreground;
            }
            if (!hasPrevColor || lastBg != cur.background) {
                appendColorSgr(hconsole->outBuf, outLen, cur.background, false);
                lastBg = cur.background;
            }
            hasPrevColor = true;

            char utf8[4];
            const std::size_t uLen = encodeUtf8(static_cast<std::uint32_t>(cur.character), utf8);
            std::memcpy(hconsole->outBuf + outLen, utf8, uLen);
            outLen += uLen;
            ++cursorCol;

            if (hconsole->prevBuffer != nullptr && idx < hconsole->prevBufferCells) {
                hconsole->prevBuffer[idx] = cur;
            }
        }
    }

    // End synchronized output frame
    if (ensureOutCapacity(hconsole, outLen + 16u)) {
        std::memcpy(hconsole->outBuf + outLen, "\x1b[?2026l", 8);
        outLen += 8;
    }

    if (outLen > 16u || full) {
        writeAll(hconsole->outFd, hconsole->outBuf, outLen);
    }

    hconsole->fullRedraw = false;
}

void FrameBuffer::setTittleBar(const co::PRIVATE_DETAILS::WCHAR_T& title) {
    titlebar = title;
    if (hconsole != nullptr && hconsole->outFd >= 0 && ::isatty(hconsole->outFd)) {
        writeOscTitle(hconsole->outFd, titlebar);
    }
}

} // namespace co::Engine

#endif // __linux__
