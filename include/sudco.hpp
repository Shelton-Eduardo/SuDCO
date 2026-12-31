#ifndef GRAPHICS_INTERFACE_HPP
#define GRAPHICS_INTERFACE_HPP

#define MAX_CHAR_SIZE 40

#include <cstdint>
#include <cstddef>
#include <atomic>

namespace co::PRIVATE_DETAILS{
    struct native_handle;

    struct WCHAR_T{
        wchar_t* buffer;
        std::uint32_t current;
        std::uint32_t max;

        WCHAR_T();
        WCHAR_T(const wchar_t* text);
        ~WCHAR_T() noexcept;
        bool operator+(wchar_t* str);
        bool operator=(wchar_t* str);
        WCHAR_T(const WCHAR_T& other);
        WCHAR_T(WCHAR_T&& other) noexcept;
        WCHAR_T& operator=(const WCHAR_T& other);
        WCHAR_T& operator=(WCHAR_T&& other) noexcept;
    };
}

namespace co{
    enum class Glyph : wchar_t;
    enum class Keyboard : std::uint8_t;
    enum class MouseButton : std::uint8_t;

    struct cell{
        co::Glyph character;
        short foreground;
        short background;
    };

    struct mouse{
        float scrollX = 0.0f;
        float scrollY = 0.0f;
        std::uint16_t x;
        std::uint16_t y;
        std::uint16_t deltaX;
        std::uint16_t deltaY;
        MouseButton buttons;
        MouseButton prevButtons;
        
        // Maybe we might need one day
        bool isDoubleClick;
        bool isMoved;
        // Bitwise Helpers
        bool IsDown(MouseButton btn) const noexcept;
        bool IsJustPressed(MouseButton btn) const noexcept;
        bool IsJustReleased(MouseButton btn) const noexcept;
        void EndFrame() noexcept;
    };

    struct TimeStap; // defined by SuSDT, but cant force end programmer to use SuSDT over Chronos 
}

namespace co::Status{
    enum class WindowState : std::uint8_t;
    enum class RecordingState : std::uint8_t;

    struct MemoryDump{
        std::uint64_t keys_pressed[4]{};
        std::uint64_t keys_held[4]{};
        std::uint64_t keys_released[4]{};
        co::cell* buffer;
        co::TimeStap* date;
        std::uint32_t width;
        std::uint32_t height;
        std::uint32_t target_fps;
        std::uint32_t current_fps;
        std::uint32_t instatenous_fps;
        co::mouse mouse;
        co::Status::RecordingState rec;
        char padding[3];
    };

    struct Replay{
        std::uint64_t keys_pressed[4]{};
        std::uint64_t keys_held[4]{};
        std::uint64_t keys_released[4]{};
        co::mouse mouse{};
        float dt{};
    };

    struct Resolution{
        std::uint32_t width;
        std::uint32_t height;
    };
}

namespace co::Status{
    Resolution getDimensions() noexcept;
}

namespace co::Images{
    struct PPM{
        co::cell* buffer;
        std::uint16_t width;
        std::uint16_t height;
    };
}

namespace co::Engine{
    class FrameBuffer{
        public:
            FrameBuffer();
            FrameBuffer(std::uint32_t w, std::uint32_t h, const co::PRIVATE_DETAILS::WCHAR_T& title = L"FrameBuffer Engine");
            virtual ~FrameBuffer() noexcept;
            FrameBuffer(const FrameBuffer& source) = delete;
            FrameBuffer(FrameBuffer&& source) noexcept = delete;
            FrameBuffer& operator=(const FrameBuffer& source) = delete;
            FrameBuffer& operator=(FrameBuffer&& source) noexcept = delete;
            void start();
            void stop() noexcept;
            co::Status::MemoryDump freeze() const noexcept;
        protected:
            //Virtual hooks implemented by the end programmer
            virtual bool on_user_create() = 0;
            virtual bool on_user_update(float time_passed) = 0; // gets in seconds, that way we can have either 0 - 1
            virtual bool on_user_destroy() = 0;
            // Helper API called by the end programmer
            void clear() noexcept;
            void draw(std::uint32_t x, std::uint32_t y, co::cell pixel) noexcept;
            void drawCircle(std::uint32_t x1, std::uint32_t y1, std::uint32_t radius, co::cell pixel) noexcept;
            void drawCircleFill(std::uint32_t x1, std::uint32_t y1, std::uint32_t radius, co::cell pixel) noexcept;
            void drawLine(std::uint32_t x1, std::uint32_t y1, std::uint32_t x2, std::uint32_t y2, co::cell pixel) noexcept;
            void drawRectangle(std::uint32_t x1, std::uint32_t y1, std::uint32_t x2, std::uint32_t y2, co::cell pixel) noexcept;
            void drawRectangleFill(std::uint32_t x1, std::uint32_t y1, std::uint32_t x2, std::uint32_t y2, co::cell pixel) noexcept;
            void drawString(std::uint32_t x, std::uint32_t y, const co::PRIVATE_DETAILS::WCHAR_T& text, std::uint16_t fg, std::uint16_t bg) noexcept;
            void drawFromImage(std::uint32_t size_x, std::uint32_t size_y, std::uint32_t center_x, std::uint32_t center_y, const co::Images::PPM& source) noexcept; // as of now, support for PPM only (so please no large images)
            // Get & Setter Functions
            std::uint32_t getScreenWidth() const noexcept;
            std::uint32_t getScreenHeight() const noexcept;
            bool isKeyPressed(co::Keyboard key) const noexcept;
            bool isKeyHeld(co::Keyboard key) const noexcept;
            co::mouse getMouse() const noexcept;
            co::PRIVATE_DETAILS::WCHAR_T getTitleBar() const noexcept;
            void setTittleBar(const co::PRIVATE_DETAILS::WCHAR_T& title);
            std::uint8_t getTargetFPS() const noexcept;
            void setTargetFPS(std::uint8_t fps) noexcept;
            void startRecord(co::Status::Replay* buffer, std::size_t Frames);
            void stopRecord() noexcept;
        private: // we also keep a hidden virtual pointer for making this an abstraction, so an additional of 8 bytes are added at byte 0x0 offset
            std::uint64_t keys_pressed[4]{};  // Input Event 8 - 39
            std::uint64_t keys_held[4]{};     // Input Event 40 - 71
            std::uint64_t keys_released[4]{}; // Input Event 72 - 103 
            co::PRIVATE_DETAILS::WCHAR_T titlebar;
            co::PRIVATE_DETAILS::native_handle* hconsole;
            co::Status::Replay* recording_buffer;
            co::cell* buffer;
            co::mouse mouse;
            const std::uint32_t ScreenWidth;  // Original Intended Size
            const std::uint32_t ScreenHeight; // Original Intended Size
            char padding[4]{};
            struct alignas(64) SharedThread{
                std::atomic<std::uint64_t> Frames_Rec;
                std::atomic<float> target_fps;
                std::atomic<float> current_fps;
                std::atomic<bool> running;
                std::atomic<co::Status::RecordingState> record_mode;
            }ThreadData;
            // Private Functions
            void poll_keys() noexcept; // only run when the console is the active on
            void poll_mouse() noexcept; // only run when the console is the active on
            void poll_events() noexcept; // no need to be active, however events can require the console to be active
            void present() noexcept; // displays on the GUI
    };
}

namespace co::Event{

}



#include "sudco.inl"

#endif // GRAPHICS_INTERFAINCE_HPP