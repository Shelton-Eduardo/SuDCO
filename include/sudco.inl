#ifndef GRAPHICS_INTERFACE_IMPLEMENTATION
#define GRAPHICS_INTERFACE_IMPLEMENTATION

#ifndef GRAPHICS_INTERFACE_HPP
    #include "sudco.hpp"
#endif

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

    enum class MouseButton : std::uint8_t {
        Left = 0b0000'0001,
        Right = 0b0000'0010,
        Middle = 0b0000'0100,
        Button4 = 0b0000'1000, // Side back
        Button5 = 0b0000'1000, // Side forward
        None    = 0b0000'0000
    };
}

namespace co::Status{
    /*
    0b 0000 ' 0000
       ││││   │││└─ Bit 0: Running      (0 = Stopped,   1 = Running)
       ││││   ││└── Bit 1: Fullscreen   (0 = Windowed,  1 = Fullscreen)
       ││││   │└─── Bit 2: Focused      (0 = Unfocused, 1 = Focused)
       ││││   └──── Bit 3: Minimized    (0 = Visible,   1 = Minimized / Hidden)
       │││└──────── Bit 4: Resized      (0 = Unchanged, 1 = Dimensions changed)
       ││└───────── Bit 5: Dirty        (0 = Clean,     1 = Needs redraw / present)
       │└────────── Bit 6: Paused       (0 = Active,    1 = Logic paused, window open)
       └─────────── Bit 7: CursorShown  (0 = Hidden,    1 = Visible)
    */
    enum class WindowState : std::uint8_t {
        None        = 0,
        Running     = 1u << 0, // 0b0000'0001
        Fullscreen  = 1u << 1, // 0b0000'0010
        Focused     = 1u << 2, // 0b0000'0100
        Minimized   = 1u << 3, // 0b0000'1000
        Resized     = 1u << 4, // 0b0001'0000
        Dirty       = 1u << 5, // 0b0010'0000
        Paused      = 1u << 6, // 0b0100'0000
        CursorShown = 1u << 7  // 0b1000'0000
    };
    enum class RecordingState : std::uint8_t{Idle = 0, Preparing = 1, Recording = 2, Playing = 3};
}

#endif