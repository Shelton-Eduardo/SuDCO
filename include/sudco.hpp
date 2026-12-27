#ifndef GRAPHICS_INTERFAINCE_HPP
#define GRAPHICS_INTERFAINCE_HPP

#include <cstdint>
#include <cstddef>
#include <atomic>

namespace co::PRIVATE_DETAILS{
    struct native_handle;

    struct WCHAR_T{
        wchar_t* buffer;
        std::uint32_t current;
        std::uint32_t max;
    };
}

namespace co{
    enum class Glyph : wchar_t {
        // -------------------------------------------------------------------------
        // Whitespace / Control
        // -------------------------------------------------------------------------
        Null             = L'\0',     //
        Space            = L' ',      //
        Nbsp             = L'\u00A0', // non-breaking space

        // -------------------------------------------------------------------------
        // Shades & Block Elements (U+2580–U+259F)
        // -------------------------------------------------------------------------
        LightShade       = L'\u2591', // ░
        MediumShade      = L'\u2592', // ▒
        DarkShade        = L'\u2593', // ▓
        FullBlock        = L'\u2588', // █

        UpperHalf        = L'\u2580', // ▀
        LowerHalf        = L'\u2584', // ▄
        LeftHalf         = L'\u258C', // ▌
        RightHalf        = L'\u2590', // ▐

        // Vertical fill steps (bottom-up: 1/8 to 7/8) — ideal for bar charts
        Lower1_8         = L'\u2581', // ▁
        Lower2_8         = L'\u2582', // ▂
        Lower3_8         = L'\u2583', // ▃
        // Lower4_8 is LowerHalf (U+2584)
        Lower5_8         = L'\u2585', // ▅
        Lower6_8         = L'\u2586', // ▆
        Lower7_8         = L'\u2587', // ▇

        // Horizontal fill steps (left-to-right: 1/8 to 7/8) — smooth progress bars
        Left1_8          = L'\u258F', // ▏
        Left2_8          = L'\u258E', // ▎
        Left3_8          = L'\u258D', // ▍
        // Left4_8 is LeftHalf (U+258C)
        Left5_8          = L'\u258B', // ▋
        Left6_8          = L'\u258A', // ▊
        Left7_8          = L'\u2589', // ▉

        // Thin edge bars
        Upper1_8         = L'\u2594', // ▔
        Right1_8         = L'\u2595', // ▕

        // 2x2 Quadrant blocks (pair with Space, Halfs, and FullBlock for all 16)
        QuadBL           = L'\u2596', // ▖
        QuadBR           = L'\u2597', // ▗
        QuadTL           = L'\u2598', // ▘
        QuadTR           = L'\u259D', // ▝
        QuadTL_BR        = L'\u259A', // ▚
        QuadTR_BL        = L'\u259E', // ▞
        QuadTL_BL_BR     = L'\u2599', // ▙
        QuadTL_TR_BL     = L'\u259B', // ▛
        QuadTL_TR_BR     = L'\u259C', // ▜
        QuadTR_BL_BR     = L'\u259F', // ▟

        // -------------------------------------------------------------------------
        // Box Drawing — Light
        // -------------------------------------------------------------------------
        BoxH             = L'\u2500', // ─
        BoxV             = L'\u2502', // │
        BoxTL            = L'\u250C', // ┌
        BoxTR            = L'\u2510', // ┐
        BoxBL            = L'\u2514', // └
        BoxBR            = L'\u2518', // ┘
        BoxTeeR          = L'\u251C', // ├
        BoxTeeL          = L'\u2524', // ┤
        BoxTeeD          = L'\u252C', // ┬
        BoxTeeU          = L'\u2534', // ┴
        BoxCross         = L'\u253C', // ┼

        // -------------------------------------------------------------------------
        // Box Drawing — Heavy
        // -------------------------------------------------------------------------
        BoxHHeavy        = L'\u2501', // ━
        BoxVHeavy        = L'\u2503', // ┃
        BoxTLHeavy       = L'\u250F', // ┏
        BoxTRHeavy       = L'\u2513', // ┓
        BoxBLHeavy       = L'\u2517', // ┗
        BoxBRHeavy       = L'\u251B', // ┛
        BoxTeeRHeavy     = L'\u2523', // ┣
        BoxTeeLHeavy     = L'\u252B', // ┫
        BoxTeeDHeavy     = L'\u2533', // ┳
        BoxTeeUHeavy     = L'\u253B', // ┻
        BoxCrossHeavy    = L'\u254B', // ╋

        // -------------------------------------------------------------------------
        // Box Drawing — Dashed
        // -------------------------------------------------------------------------
        BoxHDash2        = L'\u254C', // ╌
        BoxHDash2Heavy   = L'\u254D', // ╍
        BoxVDash2        = L'\u254E', // ╎
        BoxVDash2Heavy   = L'\u254F', // ╏
        BoxHDash3        = L'\u2504', // ┄
        BoxVDash3        = L'\u2506', // ┆
        BoxHDash4        = L'\u2508', // ┈
        BoxVDash4        = L'\u250A', // ┊

        // -------------------------------------------------------------------------
        // Box Drawing — Double & Mixed Double/Single
        // -------------------------------------------------------------------------
        BoxHDbl          = L'\u2550', // ═
        BoxVDbl          = L'\u2551', // ║
        BoxTLDbl         = L'\u2554', // ╔
        BoxTRDbl         = L'\u2557', // ╗
        BoxBLDbl         = L'\u255A', // ╚
        BoxBRDbl         = L'\u255D', // ╝
        BoxTeeRDbl       = L'\u2560', // ╠
        BoxTeeLDbl       = L'\u2563', // ╣
        BoxTeeDDbl       = L'\u2566', // ╦
        BoxTeeUDbl       = L'\u2569', // ╩
        BoxCrossDbl      = L'\u256C', // ╬

        BoxTeeRVLightHDbl = L'\u255E', // ╞
        BoxTeeRVDblHLight = L'\u255F', // ╟
        BoxTeeLVLightHDbl = L'\u2561', // ╡
        BoxTeeLVDblHLight = L'\u2562', // ╢
        BoxTeeDVLightHDbl = L'\u2564', // ╤
        BoxTeeDVDblHLight = L'\u2565', // ╥
        BoxTeeUVLightHDbl = L'\u2567', // ╧
        BoxTeeUVDblHLight = L'\u2568', // ╨
        BoxCrossVLightHDbl = L'\u256A', // ╪
        BoxCrossVDblHLight = L'\u256B', // ╫

        // -------------------------------------------------------------------------
        // Box Drawing — Rounded, Diagonals & Half-Segments
        // -------------------------------------------------------------------------
        BoxTLRound       = L'\u256D', // ╭
        BoxTRRound       = L'\u256E', // ╮
        BoxBRRound       = L'\u256F', // ╯
        BoxBLRound       = L'\u2570', // ╰
        BoxDiagUp        = L'\u2571', // ╱
        BoxDiagDown      = L'\u2572', // ╲
        BoxDiagCross     = L'\u2573', // ╳

        BoxHalfL         = L'\u2574', // ╴
        BoxHalfU         = L'\u2575', // ╵
        BoxHalfR         = L'\u2576', // ╶
        BoxHalfD         = L'\u2577', // ╷
        BoxHalfLHeavy    = L'\u2578', // ╸
        BoxHalfUHeavy    = L'\u2579', // ╹
        BoxHalfRHeavy    = L'\u257A', // ╺
        BoxHalfDHeavy    = L'\u257B', // ╻

        // -------------------------------------------------------------------------
        // Squares & Rectangles
        // -------------------------------------------------------------------------
        Square           = L'\u25A0', // ■
        SquareEmpty      = L'\u25A1', // □
        SquareRound      = L'\u25A2', // ▢
        SquareNested     = L'\u25A3', // ▣
        SquareSmall      = L'\u25AA', // ▪
        SquareSmallEmpty = L'\u25AB', // ▫
        RectH            = L'\u25AC', // ▬
        RectHEmpty       = L'\u25AD', // ▭
        RectV            = L'\u25AE', // ▮
        RectVEmpty       = L'\u25AF', // ▯

        // -------------------------------------------------------------------------
        // Triangles, Pointers & Right-Triangles
        // -------------------------------------------------------------------------
        TriU             = L'\u25B2', // ▲
        TriUEmpty        = L'\u25B3', // △
        TriUSmall        = L'\u25B4', // ▴
        TriUSmallEmpty   = L'\u25B5', // ▵
        TriR             = L'\u25B6', // ▶
        TriREmpty        = L'\u25B7', // ▷
        TriRSmall        = L'\u25B8', // ▸
        PtrR             = L'\u25BA', // ► (safer than TriR against emoji overrides)
        PtrREmpty        = L'\u25BB', // ▻
        TriD             = L'\u25BC', // ▼
        TriDEmpty        = L'\u25BD', // ▽
        TriDSmall        = L'\u25BE', // ▾
        TriL             = L'\u25C0', // ◀
        TriLEmpty        = L'\u25C1', // ◁
        TriLSmall        = L'\u25C2', // ◂
        PtrL             = L'\u25C4', // ◄ (safer than TriL against emoji overrides)
        PtrLEmpty        = L'\u25C5', // ◅

        RightTriBR       = L'\u25E2', // ◢
        RightTriBL       = L'\u25E3', // ◣
        RightTriTL       = L'\u25E4', // ◤
        RightTriTR       = L'\u25E5', // ◥

        // -------------------------------------------------------------------------
        // Diamonds & Lozenges
        // -------------------------------------------------------------------------
        Diamond          = L'\u25C6', // ◆
        DiamondEmpty     = L'\u25C7', // ◇
        DiamondNested    = L'\u25C8', // ◈
        Lozenge          = L'\u25CA', // ◊

        // -------------------------------------------------------------------------
        // Circles, Dots & Rings
        // -------------------------------------------------------------------------
        MiddleDot        = L'\u00B7', // ·
        Bullet           = L'\u2022', // •
        BulletTri        = L'\u2023', // ‣
        BulletOp         = L'\u2219', // ∙
        BulletEmpty      = L'\u25E6', // ◦
        RingOp           = L'\u2218', // ∘
        Circle           = L'\u25CF', // ●
        LargeCircle      = L'\u2B24', // ⬤
        CircleEmpty      = L'\u25CB', // ○
        LargeCircleEmpty = L'\u25EF', // ◯
        CircleDotted     = L'\u25CC', // ◌
        CircleVertFill   = L'\u25CD', // ◍
        Fisheye          = L'\u25C9', // ◉
        Bullseye         = L'\u25CE', // ◎
        CircleHalfL      = L'\u25D0', // ◐
        CircleHalfR      = L'\u25D1', // ◑
        CircleHalfB      = L'\u25D2', // ◒
        CircleHalfT      = L'\u25D3', // ◓
        CircleQuadTR     = L'\u25D4', // ◔
        CircleThreeQuart = L'\u25D5', // ◕
        HalfCircleL      = L'\u25D6', // ◖
        HalfCircleR      = L'\u25D7', // ◗
        InvBullet        = L'\u25D8', // ◘
        InvCircle        = L'\u25D9', // ◙

        // -------------------------------------------------------------------------
        // Arrows & Chevrons
        // -------------------------------------------------------------------------
        ArrowL           = L'\u2190', // ←
        ArrowU           = L'\u2191', // ↑
        ArrowR           = L'\u2192', // →
        ArrowD           = L'\u2193', // ↓
        ArrowLR          = L'\u2194', // ↔
        ArrowUD          = L'\u2195', // ↕
        ArrowUL          = L'\u2196', // ↖
        ArrowUR          = L'\u2197', // ↗
        ArrowDR          = L'\u2198', // ↘
        ArrowDL          = L'\u2199', // ↙
        ArrowDownLeftTip = L'\u21B2', // ↲
        ArrowDownRgtTip  = L'\u21B3', // ↳
        ArrowReturn      = L'\u21B5', // ↵
        ArrowCCW         = L'\u21BA', // ↺
        ArrowCW          = L'\u21BB', // ↻
        ArrowLDbl        = L'\u21D0', // ⇐
        ArrowUDbl        = L'\u21D1', // ⇑
        ArrowRDbl        = L'\u21D2', // ⇒
        ArrowDDbl        = L'\u21D3', // ⇓
        ArrowLRDbl       = L'\u21D4', // ⇔
        ArrowUDDbl       = L'\u21D5', // ⇕

        ChevL            = L'\u2039', // ‹
        ChevR            = L'\u203A', // ›
        ChevDblL         = L'\u00AB', // «
        ChevDblR         = L'\u00BB', // »
        ChevLHeavy       = L'\u276E', // ❮
        ChevRHeavy       = L'\u276F', // ❯

        // -------------------------------------------------------------------------
        // UI, Status & Checkmarks
        // -------------------------------------------------------------------------
        Ellipsis         = L'\u2026', // …
        Check            = L'\u2713', // ✓
        CheckHeavy       = L'\u2714', // ✔
        CrossX           = L'\u2715', // ✕
        CrossXHeavy      = L'\u2716', // ✖
        BallotX          = L'\u2717', // ✗
        BallotXHeavy     = L'\u2718', // ✘
        Checkbox         = L'\u2610', // ☐
        CheckboxCheck    = L'\u2611', // ☑
        CheckboxX        = L'\u2612', // ☒
        Star             = L'\u2605', // ★
        StarEmpty        = L'\u2606', // ☆
        Flag             = L'\u2691', // ⚑
        FlagEmpty        = L'\u2690', // ⚐
        Home             = L'\u2302', // ⌂
        Command          = L'\u2318', // ⌘

        // -------------------------------------------------------------------------
        // Classic Game / CP437 / Suits
        // -------------------------------------------------------------------------
        FaceLight        = L'\u263A', // ☺
        FaceDark         = L'\u263B', // ☻
        Sun              = L'\u263C', // ☼
        Female           = L'\u2640', // ♀
        Male             = L'\u2642', // ♂
        Spade            = L'\u2660', // ♠
        Club             = L'\u2663', // ♣
        Heart            = L'\u2665', // ♥
        DiamondSuit      = L'\u2666', // ♦
        Note             = L'\u266A', // ♪
        NoteDbl          = L'\u266B', // ♫

        // -------------------------------------------------------------------------
        // Math, Units & Telemetry (HUD / Timers)
        // -------------------------------------------------------------------------
        Degree           = L'\u00B0', // °
        PlusMinus        = L'\u00B1', // ±
        Sup2             = L'\u00B2', // ²
        Sup3             = L'\u00B3', // ³
        Micro            = L'\u00B5', // µ
        Multiply         = L'\u00D7', // ×
        Divide           = L'\u00F7', // ÷
        Delta            = L'\u0394', // Δ
        Sigma            = L'\u03A3', // Σ
        Omega            = L'\u03A9', // Ω
        Pi               = L'\u03C0', // π
        EnDash           = L'\u2013', // –
        EmDash           = L'\u2014', // —
        Prime            = L'\u2032', // ′
        DoublePrime      = L'\u2033', // ″
        Sqrt             = L'\u221A', // √
        Infinity         = L'\u221E', // ∞
        Approx           = L'\u2248', // ≈
        NotEqual         = L'\u2260', // ≠
        Identical        = L'\u2261', // ≡ 
        LessEqual        = L'\u2264', // ≤
        GreaterEqual     = L'\u2265', // ≥
        Section          = L'\u00A7', // §
        Pilcrow          = L'\u00B6', // ¶
        BrailleFull      = L'\u28FF'  // ⣿
    };

    enum class Keyboard : std::uint8_t {
        None        = 0x00,
        // Mouse buttons
        MouseLeft   = 0x01,
        MouseRight  = 0x02,
        MouseMiddle = 0x04,
        // Control keys
        Backspace   = 0x08,
        Tab         = 0x09,
        Enter       = 0x0D,
        Shift       = 0x10,
        Control     = 0x11,
        Alt         = 0x12,
        Pause       = 0x13,
        CapsLock    = 0x14,
        Escape      = 0x1B,
        Space       = 0x20,
        // Navigation
        PageUp      = 0x21,
        PageDown    = 0x22,
        End         = 0x23,
        Home        = 0x24,
        Left        = 0x25,
        Up          = 0x26,
        Right       = 0x27,
        Down        = 0x28,
        Insert      = 0x2D,
        Delete      = 0x2E,
        // Numbers (top row, close to F keys)
        Num0 = 0x30, Num1 = 0x31, Num2 = 0x32, Num3 = 0x33, Num4 = 0x34,
        Num5 = 0x35, Num6 = 0x36, Num7 = 0x37, Num8 = 0x38, Num9 = 0x39,
        // Letters (ASCII uppercase matches Win32 VK codes)
        A = 0x41, B = 0x42, C = 0x43, D = 0x44, E = 0x45, F = 0x46, G = 0x47,
        H = 0x48, I = 0x49, J = 0x4A, K = 0x4B, L = 0x4C, M = 0x4D, N = 0x4E,
        O = 0x4F, P = 0x50, Q = 0x51, R = 0x52, S = 0x53, T = 0x54, U = 0x55,
        V = 0x56, W = 0x57, X = 0x58, Y = 0x59, Z = 0x5A,
        // Numpad
        Numpad0 = 0x60, Numpad1 = 0x61, Numpad2 = 0x62, Numpad3 = 0x63, Numpad4 = 0x64,
        Numpad5 = 0x65, Numpad6 = 0x66, Numpad7 = 0x67, Numpad8 = 0x68, Numpad9 = 0x69,
        Multiply = 0x6A, Add = 0x6B, Subtract = 0x6D, Decimal = 0x6E, Divide = 0x6F,
        // Function keys
        F1 = 0x70, F2 = 0x71, F3 = 0x72, F4  = 0x73, F5  = 0x74, F6  = 0x75,
        F7 = 0x76, F8 = 0x77, F9 = 0x78, F10 = 0x79, F11 = 0x7A, F12 = 0x7B,
        // Left/Right modifiers
        LeftShift   = 0xA0, RightShift   = 0xA1,
        LeftControl = 0xA2, RightControl = 0xA3,
        LeftAlt     = 0xA4, RightAlt     = 0xA5
    };

    struct cell{
        co::Glyph character;
        short foreground;
        short background;
    };

    struct mouse{
        std::uint16_t x;
        std::uint16_t y;
    };

    struct PPM{ // parsing done on constructor;
        unsigned char* values;
    };

    struct MemoryDump{
        co::PRIVATE_DETAILS::WCHAR_T titlebar;
        co::PRIVATE_DETAILS::native_handle* hconsole;
        co::cell* buffer;
        std::uint32_t ScreenWidth;
        std::uint32_t ScreenHeight;
        std::uint64_t keys[4];
        co::mouse mouse;
        std::uint8_t target_fps;    
        bool is_focused;           
        bool running;              
        char padding[1];
    };

    struct Replay{
        std::uint64_t keys_pressed[4];
        std::uint64_t keys_held[4];
        co::mouse mouse;
    };
}

namespace co::Engine{
    class FrameBuffer{
        public:
            FrameBuffer();
            FrameBuffer(std::uint32_t w, std::uint32_t h);
            virtual ~FrameBuffer() noexcept;
            FrameBuffer(const FrameBuffer& source) = delete;
            FrameBuffer(FrameBuffer&& source) noexcept = delete;
            FrameBuffer& operator=(const FrameBuffer& source) = delete;
            FrameBuffer& operator=(FrameBuffer&& source) noexcept = delete;
            void start();
            void stop() noexcept;
            co::MemoryDump freeze() const noexcept;
        protected:
            //Virtual hooks implemented by the end programmer
            virtual bool on_user_create() = 0;
            virtual bool on_user_update(float time_passed) = 0;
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
            void drawFromImage(std::uint32_t size_x, std::uint32_t size_y, std::uint32_t center_x, std::uint32_t center_y, co::PPM& source) noexcept; // as of now, support for PPM only (so please no large images)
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
            void startRecord(Replay* buffer, std::size_t Frames);
            void stopRecord() noexcept;
        private: // we also keep a hidden virtual pointer for making this an abstraction, so an additional of 8 bytes are added at byte 0x0 offset
            co::PRIVATE_DETAILS::WCHAR_T titlebar; // 16 bytes alligned for 8
            co::PRIVATE_DETAILS::native_handle* hconsole;
            co::cell* buffer;
            const std::uint32_t ScreenWidth;
            const std::uint32_t ScreenHeight;
            std::uint64_t keys_pressed[4];
            std::uint64_t keys_held[4];
            co::mouse mouse;
            std::atomic<std::uint8_t> record_mode; // 0 = Idle, 1 = Recording, 2 = Playing
            std::atomic<std::uint8_t> target_fps;    
            std::atomic<bool> is_focused;           
            std::atomic<bool> running;              
            // Private Functions
            void poll_keys() noexcept; // only run when the console is the active on
            void poll_mouse() noexcept; // only run when the console is the active on
            void poll_events() noexcept; // no need to be active, however events can require the console to be active
            void present() noexcept; // displays on the GUI
    };
}

namespace co::Event{

}




#endif GRAPHICS_INTERFAINCE_HPP