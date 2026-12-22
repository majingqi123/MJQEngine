#pragma once

#include <MJQ/Core/Types.h>

#include <cstdint>

namespace MJQ::Platform
{
/**
 * @brief Cursor visibility and capture mode for a platform window.
 */
enum class CursorMode : std::uint8_t
{
    Normal = 0,
    Hidden = 1,
    Locked = 2
};

/**
 * @brief Mouse button identifiers matching GLFW_MOUSE_BUTTON_1..8.
 */
enum class MouseButton : std::uint8_t
{
    Left = 0,
    Right = 1,
    Middle = 2,
    Button4 = 3,
    Button5 = 4,
    Button6 = 5,
    Button7 = 6,
    Button8 = 7,
    Count = 8
};

/**
 * @brief Bitmask flags representing active keyboard modifiers.
 */
enum class KeyModifiers : std::uint8_t
{
    Empty = 0,
    Shift = 1U << 0U,
    Control = 1U << 1U,
    Alt = 1U << 2U,
    Super = 1U << 3U,
    CapsLock = 1U << 4U,
    NumLock = 1U << 5U
};

/**
 * @brief Frozen dense keyboard key enumeration (0..120, Count = 121) mapped 1:1 from GLFW key codes.
 *
 * Avoids platform macro collisions (uses Unknown instead of None and DeleteKey instead of Delete).
 */
enum class KeyCode : std::uint16_t
{
    Unknown = 0,

    // Letters (GLFW_KEY_A..Z = 65..90)
    A = 1,
    B = 2,
    C = 3,
    D = 4,
    E = 5,
    F = 6,
    G = 7,
    H = 8,
    I = 9,
    J = 10,
    K = 11,
    L = 12,
    M = 13,
    N = 14,
    O = 15,
    P = 16,
    Q = 17,
    R = 18,
    S = 19,
    T = 20,
    U = 21,
    V = 22,
    W = 23,
    X = 24,
    Y = 25,
    Z = 26,

    // Digits (GLFW_KEY_0..9 = 48..57)
    Digit0 = 27,
    Digit1 = 28,
    Digit2 = 29,
    Digit3 = 30,
    Digit4 = 31,
    Digit5 = 32,
    Digit6 = 33,
    Digit7 = 34,
    Digit8 = 35,
    Digit9 = 36,

    // Punctuation and international keys
    Space = 37,        // GLFW_KEY_SPACE (32)
    Apostrophe = 38,   // GLFW_KEY_APOSTROPHE (39)
    Comma = 39,        // GLFW_KEY_COMMA (44)
    Minus = 40,        // GLFW_KEY_MINUS (45)
    Period = 41,       // GLFW_KEY_PERIOD (46)
    Slash = 42,        // GLFW_KEY_SLASH (47)
    Semicolon = 43,    // GLFW_KEY_SEMICOLON (59)
    Equal = 44,        // GLFW_KEY_EQUAL (61)
    LeftBracket = 45,  // GLFW_KEY_LEFT_BRACKET (91)
    Backslash = 46,    // GLFW_KEY_BACKSLASH (92)
    RightBracket = 47, // GLFW_KEY_RIGHT_BRACKET (93)
    GraveAccent = 48,  // GLFW_KEY_GRAVE_ACCENT (96)
    World1 = 49,       // GLFW_KEY_WORLD_1 (161)
    World2 = 50,       // GLFW_KEY_WORLD_2 (162)

    // Editing and navigation keys
    Escape = 51,      // GLFW_KEY_ESCAPE (256)
    Enter = 52,       // GLFW_KEY_ENTER (257)
    Tab = 53,         // GLFW_KEY_TAB (258)
    Backspace = 54,   // GLFW_KEY_BACKSPACE (259)
    Insert = 55,      // GLFW_KEY_INSERT (260)
    DeleteKey = 56,   // GLFW_KEY_DELETE (261)
    Right = 57,       // GLFW_KEY_RIGHT (262)
    Left = 58,        // GLFW_KEY_LEFT (263)
    Down = 59,        // GLFW_KEY_DOWN (264)
    Up = 60,          // GLFW_KEY_UP (265)
    PageUp = 61,      // GLFW_KEY_PAGE_UP (266)
    PageDown = 62,    // GLFW_KEY_PAGE_DOWN (267)
    Home = 63,        // GLFW_KEY_HOME (268)
    End = 64,         // GLFW_KEY_END (269)
    CapsLock = 65,    // GLFW_KEY_CAPS_LOCK (280)
    ScrollLock = 66,  // GLFW_KEY_SCROLL_LOCK (281)
    NumLock = 67,     // GLFW_KEY_NUM_LOCK (282)
    PrintScreen = 68, // GLFW_KEY_PRINT_SCREEN (283)
    Pause = 69,       // GLFW_KEY_PAUSE (284)

    // Function keys (GLFW_KEY_F1..F25 = 290..314)
    F1 = 70,
    F2 = 71,
    F3 = 72,
    F4 = 73,
    F5 = 74,
    F6 = 75,
    F7 = 76,
    F8 = 77,
    F9 = 78,
    F10 = 79,
    F11 = 80,
    F12 = 81,
    F13 = 82,
    F14 = 83,
    F15 = 84,
    F16 = 85,
    F17 = 86,
    F18 = 87,
    F19 = 88,
    F20 = 89,
    F21 = 90,
    F22 = 91,
    F23 = 92,
    F24 = 93,
    F25 = 94,

    // Keypad keys (GLFW_KEY_KP_0..KP_EQUAL = 320..336)
    Keypad0 = 95,
    Keypad1 = 96,
    Keypad2 = 97,
    Keypad3 = 98,
    Keypad4 = 99,
    Keypad5 = 100,
    Keypad6 = 101,
    Keypad7 = 102,
    Keypad8 = 103,
    Keypad9 = 104,
    KeypadDecimal = 105,
    KeypadDivide = 106,
    KeypadMultiply = 107,
    KeypadSubtract = 108,
    KeypadAdd = 109,
    KeypadEnter = 110,
    KeypadEqual = 111,

    // Modifiers and menu key (GLFW_KEY_LEFT_SHIFT..MENU = 340..348)
    LeftShift = 112,
    LeftControl = 113,
    LeftAlt = 114,
    LeftSuper = 115,
    RightShift = 116,
    RightControl = 117,
    RightAlt = 118,
    RightSuper = 119,
    Menu = 120,

    Count = 121
};
} // namespace MJQ::Platform

MJQ_ENABLE_BITMASK_OPERATORS(MJQ::Platform::KeyModifiers);
