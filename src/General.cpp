// helper Functions
#include "sudco.hpp"

namespace {
    std::uint32_t GetLength(const wchar_t* str) {
        if (!str) return 0;
        std::uint32_t len = 0;
        while (str[len] != L'\0') {
            ++len;
        }
        return len;
    }

    void CopyChars(wchar_t* dest, const wchar_t* src, std::uint32_t count) {
        for (std::uint32_t i = 0; i < count; ++i) {
            dest[i] = src[i];
        }
    }
}

namespace co::PRIVATE_DETAILS{
    WCHAR_T::WCHAR_T() : buffer(nullptr), current(0), max(16) {
        buffer = static_cast<wchar_t*>(::operator new(max * sizeof(wchar_t)));
        buffer[0] = L'\0';
    }

    // Parameterized constructor
    WCHAR_T::WCHAR_T(const wchar_t* text) : buffer(nullptr), current(0), max(0) {
        if (!text) {
            max = 16;
            buffer = static_cast<wchar_t*>(::operator new(max * sizeof(wchar_t)));
            buffer[0] = L'\0';
            return;
        }

        std::uint32_t len = GetLength(text);
        current = len;
        max = len + 1;

        buffer = static_cast<wchar_t*>(::operator new(max * sizeof(wchar_t)));
        CopyChars(buffer, text, max);
    }

    WCHAR_T::~WCHAR_T() noexcept{
        if (buffer) {
            ::operator delete(buffer);
            buffer = nullptr;
            current = max = 0;
        }
    }

    bool WCHAR_T::operator+(wchar_t* str) {
        if (!str) return false;

        std::uint32_t addLen = GetLength(str);
        if (addLen == 0) return true;

        if (current + addLen + 1 > max) {
            std::uint32_t newMax = (current + addLen + 1) * 2;
            wchar_t* newBuffer = static_cast<wchar_t*>(::operator new(newMax * sizeof(wchar_t)));

            if (buffer && current > 0) {
                CopyChars(newBuffer, buffer, current);
            }

            ::operator delete(buffer);
            buffer = newBuffer;
            max = newMax;
        }

        CopyChars(buffer + current, str, addLen + 1); // Copies str + L'\0'
        current += addLen;
        return true;
    }

    // Replaces current string with 'str'
    bool WCHAR_T::operator=(wchar_t* str) {
        if (!str) {
            current = 0;
            if (buffer && max > 0) buffer[0] = L'\0';
            return false;
        }

        std::uint32_t newLen = GetLength(str);

        if (newLen + 1 > max) {
            std::uint32_t newMax = newLen + 1;
            wchar_t* newBuffer = static_cast<wchar_t*>(::operator new(newMax * sizeof(wchar_t)));

            ::operator delete(buffer);
            buffer = newBuffer;
            max = newMax;
        }

        CopyChars(buffer, str, newLen + 1); // Copies str + L'\0'
        current = newLen;
        return true;
    }

    WCHAR_T::WCHAR_T(const WCHAR_T& other) : buffer(nullptr), current(other.current), max(other.max) {
        if (max > 0) {
            buffer = static_cast<wchar_t*>(::operator new(max * sizeof(wchar_t)));
            if (other.buffer) {
                CopyChars(buffer, other.buffer, current + 1);
            } else {
                buffer[0] = L'\0';
            }
        }
    }

    WCHAR_T::WCHAR_T(WCHAR_T&& other) noexcept
        : buffer(other.buffer), current(other.current), max(other.max) {
        other.buffer = nullptr;
        other.current = 0;
        other.max = 0;
    }

    WCHAR_T& WCHAR_T::operator=(const WCHAR_T& other) {
        if (this != &other) {
            wchar_t* newBuf = nullptr;
            if (other.max > 0) {
                newBuf = static_cast<wchar_t*>(::operator new(other.max * sizeof(wchar_t)));
                if (other.buffer) {
                    CopyChars(newBuf, other.buffer, other.current + 1);
                } else {
                    newBuf[0] = L'\0';
                }
            }
            ::operator delete(buffer);
            buffer = newBuf;
            current = other.current;
            max = other.max;
        }
        return *this;
    }

    WCHAR_T& WCHAR_T::operator=(WCHAR_T&& other) noexcept {
        if (this != &other) {
            ::operator delete(buffer);
            buffer = other.buffer;
            current = other.current;
            max = other.max;
            other.buffer = nullptr;
            other.current = 0;
            other.max = 0;
        }
        return *this;
    }
}

namespace co{
    constexpr MouseButton operator|(MouseButton a, MouseButton b) {
        return static_cast<MouseButton>(static_cast<std::uint8_t>(a) | static_cast<std::uint8_t>(b));
    }
    constexpr MouseButton operator&(MouseButton a, MouseButton b) {
        return static_cast<MouseButton>(static_cast<std::uint8_t>(a) & static_cast<std::uint8_t>(b));
    }
    constexpr MouseButton operator~(MouseButton a) {
        return static_cast<MouseButton>(~static_cast<std::uint8_t>(a));
    }

    bool mouse::IsDown(MouseButton btn) const noexcept{
        return (buttons & btn) != MouseButton::None;
    }

    bool mouse::IsJustPressed(MouseButton btn) const noexcept{
        return ((buttons & btn) != MouseButton::None) && 
            ((prevButtons & btn) == MouseButton::None);
    }

    bool mouse::IsJustReleased(MouseButton btn) const noexcept{
        return ((buttons & btn) == MouseButton::None) && 
            ((prevButtons & btn) != MouseButton::None);
    }

    void mouse::EndFrame() noexcept{
        prevButtons   = buttons;
        deltaX        = 0;
        deltaY        = 0;
        scrollX       = 0.0f;
        scrollY       = 0.0f;
        isDoubleClick = false;
        isMoved       = false;
    }
    
}

namespace co::Engine{

    void FrameBuffer::clear() noexcept {
        if (buffer == nullptr) return;

        const std::size_t totalCells = static_cast<std::size_t>(ScreenWidth) * static_cast<std::size_t>(ScreenHeight);
        const co::cell blank{ co::Glyph::Space, 0, 0 };
        
        for (std::size_t i = 0; i < totalCells; ++i) buffer[i] = blank;
    }

    void FrameBuffer::draw(std::uint32_t x, std::uint32_t y, co::cell pixel) noexcept {
        if (buffer == nullptr || x >= ScreenWidth || y >= ScreenHeight) return;
        buffer[static_cast<std::size_t>(y) * static_cast<std::size_t>(ScreenWidth) + static_cast<std::size_t>(x)] = pixel;
    }

    void FrameBuffer::drawCircle(std::uint32_t x1, std::uint32_t y1, std::uint32_t radius, co::cell pixel) noexcept {
        if (buffer == nullptr) return;

        std::int64_t cx = static_cast<std::int64_t>(x1);
        std::int64_t cy = static_cast<std::int64_t>(y1);
        std::int64_t x  = 0;
        std::int64_t y  = static_cast<std::int64_t>(radius);
        std::int64_t d  = 3 - 2 * y;

        auto plot = [&](std::int64_t px, std::int64_t py) noexcept {
            if (px >= 0 && py >= 0 && px < static_cast<std::int64_t>(ScreenWidth) && py < static_cast<std::int64_t>(ScreenHeight)) {
                draw(static_cast<std::uint32_t>(px), static_cast<std::uint32_t>(py), pixel);
            }
        };

        while (y >= x) {
            plot(cx + x, cy + y);
            plot(cx - x, cy + y);
            plot(cx + x, cy - y);
            plot(cx - x, cy - y);
            plot(cx + y, cy + x);
            plot(cx - y, cy + x);
            plot(cx + y, cy - x);
            plot(cx - y, cy - x);

            ++x;
            if (d > 0) {
                --y;
                d += 4 * (x - y) + 10;
            } else {
                d += 4 * x + 6;
            }
        }
    }

    void FrameBuffer::drawCircleFill(std::uint32_t x1, std::uint32_t y1, std::uint32_t radius, co::cell pixel) noexcept {
        if (buffer == nullptr) {
            return;
        }

        std::int64_t cx = static_cast<std::int64_t>(x1);
        std::int64_t cy = static_cast<std::int64_t>(y1);
        std::int64_t x  = 0;
        std::int64_t y  = static_cast<std::int64_t>(radius);
        std::int64_t d  = 3 - 2 * static_cast<std::int64_t>(radius);

        auto hline = [&](std::int64_t startX, std::int64_t endX, std::int64_t py) noexcept {
            if (py < 0 || py >= static_cast<std::int64_t>(ScreenHeight)) {
                return;
            }
            if (startX > endX) {
                std::int64_t tmp = startX;
                startX = endX;
                endX = tmp;
            }
            if (endX < 0 || startX >= static_cast<std::int64_t>(ScreenWidth)) {
                return;
            }
            if (startX < 0) startX = 0;
            if (endX >= static_cast<std::int64_t>(ScreenWidth)) endX = static_cast<std::int64_t>(ScreenWidth) - 1;

            for (std::int64_t px = startX; px <= endX; ++px) {
                draw(static_cast<std::uint32_t>(px), static_cast<std::uint32_t>(py), pixel);
            }
        };

        while (y >= x) {
            hline(cx - x, cx + x, cy + y);
            hline(cx - x, cx + x, cy - y);
            hline(cx - y, cx + y, cy + x);
            hline(cx - y, cx + y, cy - x);

            ++x;
            if (d > 0) {
                --y;
                d += 4 * (x - y) + 10;
            } else {
                d += 4 * x + 6;
            }
        }
    }

    void FrameBuffer::drawLine(std::uint32_t x1, std::uint32_t y1, std::uint32_t x2, std::uint32_t y2, co::cell pixel) noexcept {
        if (buffer == nullptr) {
            return;
        }

        std::int64_t x  = static_cast<std::int64_t>(x1);
        std::int64_t y  = static_cast<std::int64_t>(y1);
        std::int64_t tx = static_cast<std::int64_t>(x2);
        std::int64_t ty = static_cast<std::int64_t>(y2);

        std::int64_t dx  = (tx > x) ? (tx - x) : (x - tx);
        std::int64_t dy  = (ty > y) ? -(ty - y) : -(y - ty);
        std::int64_t sx  = (x < tx) ? 1 : -1;
        std::int64_t sy  = (y < ty) ? 1 : -1;
        std::int64_t err = dx + dy;

        while (true) {
            draw(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y), pixel);
            if (x == tx && y == ty) {
                break;
            }
            std::int64_t e2 = 2 * err;
            if (e2 >= dy) {
                err += dy;
                x += sx;
            }
            if (e2 <= dx) {
                err += dx;
                y += sy;
            }
        }
    }

    void FrameBuffer::drawRectangle(std::uint32_t x1, std::uint32_t y1, std::uint32_t x2, std::uint32_t y2, co::cell pixel) noexcept {
        if (buffer == nullptr) {
            return;
        }

        std::uint32_t minX = (x1 < x2) ? x1 : x2;
        std::uint32_t maxX = (x1 > x2) ? x1 : x2;
        std::uint32_t minY = (y1 < y2) ? y1 : y2;
        std::uint32_t maxY = (y1 > y2) ? y1 : y2;

        for (std::uint32_t x = minX; x <= maxX; ++x) {
            draw(x, minY, pixel);
            draw(x, maxY, pixel);
        }
        for (std::uint32_t y = minY + 1; y < maxY; ++y) {
            draw(minX, y, pixel);
            draw(maxX, y, pixel);
        }
    }

    void FrameBuffer::drawRectangleFill(std::uint32_t x1, std::uint32_t y1, std::uint32_t x2, std::uint32_t y2, co::cell pixel) noexcept {
        if (buffer == nullptr) {
            return;
        }

        std::uint32_t minX = (x1 < x2) ? x1 : x2;
        std::uint32_t maxX = (x1 > x2) ? x1 : x2;
        std::uint32_t minY = (y1 < y2) ? y1 : y2;
        std::uint32_t maxY = (y1 > y2) ? y1 : y2;

        if (minX >= ScreenWidth || minY >= ScreenHeight) {
            return;
        }
        if (maxX >= ScreenWidth)  maxX = ScreenWidth - 1;
        if (maxY >= ScreenHeight) maxY = ScreenHeight - 1;

        for (std::uint32_t y = minY; y <= maxY; ++y) {
            for (std::uint32_t x = minX; x <= maxX; ++x) {
                draw(x, y, pixel);
            }
        }
    }

    void FrameBuffer::drawString(std::uint32_t x, std::uint32_t y, const co::PRIVATE_DETAILS::WCHAR_T& text, std::uint16_t fg, std::uint16_t bg) noexcept {
        if (buffer == nullptr || text.buffer == nullptr || y >= ScreenHeight) {
            return;
        }

        std::uint32_t len = text.current;
        for (std::uint32_t i = 0; i < len; ++i) {
            if (text.buffer[i] == L'\0') {
                break;
            }
            std::uint32_t targetX = x + i;
            if (targetX >= ScreenWidth) {
                break;
            }
            co::cell glyphCell{
                static_cast<co::Glyph>(text.buffer[i]),
                static_cast<short>(fg),
                static_cast<short>(bg)
            };
            draw(targetX, y, glyphCell);
        }
    }

    void FrameBuffer::drawFromImage(std::uint32_t size_x, std::uint32_t size_y, std::uint32_t center_x, std::uint32_t center_y, const co::Images::PPM& source) noexcept{
        return ;
    }

    // Getters & Setters

    std::uint32_t FrameBuffer::getScreenWidth() const noexcept {
        return ScreenWidth;
    }

    std::uint32_t FrameBuffer::getScreenHeight() const noexcept {
        return ScreenHeight;
    }

    bool FrameBuffer::isKeyPressed(co::Keyboard key) const noexcept {
        const std::uint8_t code = static_cast<std::uint8_t>(key);
        return (keys_pressed[code >> 6] & (1ULL << (code & 63))) != 0;
    }

    bool FrameBuffer::isKeyHeld(co::Keyboard key) const noexcept {
        const std::uint8_t code = static_cast<std::uint8_t>(key);
        return (keys_held[code >> 6] & (1ULL << (code & 63))) != 0;
    }

    co::mouse FrameBuffer::getMouse() const noexcept {
        return mouse;
    }

    co::PRIVATE_DETAILS::WCHAR_T FrameBuffer::getTitleBar() const noexcept {
        return titlebar;
    }

    std::uint8_t FrameBuffer::getTargetFPS() const noexcept {
        return ThreadData.target_fps.load(std::memory_order_relaxed);
    }

    void FrameBuffer::setTargetFPS(std::uint8_t fps) noexcept {
        ThreadData.target_fps.store(fps, std::memory_order_relaxed);
    }

    void FrameBuffer::startRecord(co::Status::Replay* buffer, std::size_t Frames) {
        if (buffer == nullptr || Frames == 0) {
            return;
        }

        recording_buffer = buffer;
        ThreadData.Frames_Rec.store(Frames, std::memory_order_relaxed);
        ThreadData.record_mode.store(co::Status::RecordingState::Recording, std::memory_order_release);
    }

    void FrameBuffer::stopRecord() noexcept {
        ThreadData.record_mode.store(co::Status::RecordingState::Idle, std::memory_order_release);
        recording_buffer = nullptr;
        ThreadData.Frames_Rec.store(0, std::memory_order_relaxed);
    }

}