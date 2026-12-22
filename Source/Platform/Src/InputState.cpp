#include <MJQ/Platform/InputState.h>

namespace MJQ::Platform
{
namespace
{
constexpr unsigned int kBitDown = 1U << 0U;
constexpr unsigned int kBitPressed = 1U << 1U;
constexpr unsigned int kBitReleased = 1U << 2U;

[[nodiscard]] bool IsValidKey(KeyCode key) noexcept
{
    const auto idx = static_cast<std::uint16_t>(key);
    return key != KeyCode::Unknown && idx < static_cast<std::uint16_t>(KeyCode::Count);
}

[[nodiscard]] bool IsValidMouseButton(MouseButton button) noexcept
{
    return static_cast<std::uint8_t>(button) < static_cast<std::uint8_t>(MouseButton::Count);
}
} // namespace

void InputState::BeginFrame() noexcept
{
    constexpr unsigned int kEdgeMask = kBitPressed | kBitReleased;
    for (std::uint8_t& slot : m_keySlots)
    {
        slot = static_cast<std::uint8_t>(static_cast<unsigned int>(slot) & ~kEdgeMask);
    }
    for (std::uint8_t& slot : m_mouseSlots)
    {
        slot = static_cast<std::uint8_t>(static_cast<unsigned int>(slot) & ~kEdgeMask);
    }
    m_deltaX = 0.0;
    m_deltaY = 0.0;
    m_scrollX = 0.0;
    m_scrollY = 0.0;
}

void InputState::ResetAll() noexcept
{
    for (std::uint8_t& slot : m_keySlots)
    {
        slot = 0U;
    }
    for (std::uint8_t& slot : m_mouseSlots)
    {
        slot = 0U;
    }
    m_cursorX = 0.0;
    m_cursorY = 0.0;
    m_deltaX = 0.0;
    m_deltaY = 0.0;
    m_scrollX = 0.0;
    m_scrollY = 0.0;
    m_modifiers = KeyModifiers::Empty;
    m_hasCursorAnchor = false;
}

void InputState::OnKeyAction(KeyCode key, bool isPressed, bool isRepeat, KeyModifiers modifiers) noexcept
{
    m_modifiers = modifiers;
    if (!IsValidKey(key))
    {
        return;
    }
    std::uint8_t& slot = m_keySlots[static_cast<std::size_t>(key)];
    if (isPressed)
    {
        slot = static_cast<std::uint8_t>(static_cast<unsigned int>(slot) | kBitDown);
        if (!isRepeat)
        {
            slot = static_cast<std::uint8_t>(static_cast<unsigned int>(slot) | kBitPressed);
        }
    }
    else
    {
        slot = static_cast<std::uint8_t>((static_cast<unsigned int>(slot) & ~kBitDown) | kBitReleased);
    }
}

void InputState::OnMouseButtonAction(MouseButton button, bool isPressed, KeyModifiers modifiers) noexcept
{
    m_modifiers = modifiers;
    if (!IsValidMouseButton(button))
    {
        return;
    }
    std::uint8_t& slot = m_mouseSlots[static_cast<std::size_t>(button)];
    if (isPressed)
    {
        slot = static_cast<std::uint8_t>(static_cast<unsigned int>(slot) | kBitDown | kBitPressed);
    }
    else
    {
        slot = static_cast<std::uint8_t>((static_cast<unsigned int>(slot) & ~kBitDown) | kBitReleased);
    }
}

void InputState::OnCursorMoved(double x, double y) noexcept
{
    if (!m_hasCursorAnchor)
    {
        m_cursorX = x;
        m_cursorY = y;
        m_hasCursorAnchor = true;
        return;
    }
    m_deltaX += (x - m_cursorX);
    m_deltaY += (y - m_cursorY);
    m_cursorX = x;
    m_cursorY = y;
}

void InputState::OnScroll(double xOffset, double yOffset) noexcept
{
    m_scrollX += xOffset;
    m_scrollY += yOffset;
}

void InputState::OnFocusLost() noexcept
{
    for (std::uint8_t& slot : m_keySlots)
    {
        if ((static_cast<unsigned int>(slot) & kBitDown) != 0U)
        {
            slot = static_cast<std::uint8_t>((static_cast<unsigned int>(slot) & ~kBitDown) | kBitReleased);
        }
    }
    for (std::uint8_t& slot : m_mouseSlots)
    {
        if ((static_cast<unsigned int>(slot) & kBitDown) != 0U)
        {
            slot = static_cast<std::uint8_t>((static_cast<unsigned int>(slot) & ~kBitDown) | kBitReleased);
        }
    }
    m_modifiers = KeyModifiers::Empty;
    m_hasCursorAnchor = false;
    m_deltaX = 0.0;
    m_deltaY = 0.0;
}

void InputState::ResetCursorDeltaAnchor() noexcept
{
    m_hasCursorAnchor = false;
    m_deltaX = 0.0;
    m_deltaY = 0.0;
}

bool InputState::IsKeyDown(KeyCode key) const noexcept
{
    return IsValidKey(key) && (static_cast<unsigned int>(m_keySlots[static_cast<std::size_t>(key)]) & kBitDown) != 0U;
}

bool InputState::WasKeyPressed(KeyCode key) const noexcept
{
    return IsValidKey(key) &&
           (static_cast<unsigned int>(m_keySlots[static_cast<std::size_t>(key)]) & kBitPressed) != 0U;
}

bool InputState::WasKeyReleased(KeyCode key) const noexcept
{
    return IsValidKey(key) &&
           (static_cast<unsigned int>(m_keySlots[static_cast<std::size_t>(key)]) & kBitReleased) != 0U;
}

bool InputState::IsMouseButtonDown(MouseButton button) const noexcept
{
    return IsValidMouseButton(button) &&
           (static_cast<unsigned int>(m_mouseSlots[static_cast<std::size_t>(button)]) & kBitDown) != 0U;
}

bool InputState::WasMouseButtonPressed(MouseButton button) const noexcept
{
    return IsValidMouseButton(button) &&
           (static_cast<unsigned int>(m_mouseSlots[static_cast<std::size_t>(button)]) & kBitPressed) != 0U;
}

bool InputState::WasMouseButtonReleased(MouseButton button) const noexcept
{
    return IsValidMouseButton(button) &&
           (static_cast<unsigned int>(m_mouseSlots[static_cast<std::size_t>(button)]) & kBitReleased) != 0U;
}

KeyModifiers InputState::GetModifiers() const noexcept
{
    return m_modifiers;
}

Core::Math::Vec2 InputState::GetMousePosition() const noexcept
{
    return Core::Math::Vec2{static_cast<float>(m_cursorX), static_cast<float>(m_cursorY)};
}

Core::Math::Vec2 InputState::GetMouseDelta() const noexcept
{
    return Core::Math::Vec2{static_cast<float>(m_deltaX), static_cast<float>(m_deltaY)};
}

Core::Math::Vec2 InputState::GetScrollDelta() const noexcept
{
    return Core::Math::Vec2{static_cast<float>(m_scrollX), static_cast<float>(m_scrollY)};
}
} // namespace MJQ::Platform
