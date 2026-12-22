#include <MJQ/Platform/InputState.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

TEST_CASE("InputState key edge latching, repeat filtering, and bounds safety", "[Platform][Input]")
{
    using namespace MJQ::Platform;
    InputState input;

    // Out-of-range and Unknown keys/buttons must be ignored safely.
    // NOLINTBEGIN(clang-analyzer-optin.core.EnumCastOutOfRange) -- Intentionally testing fixed-underlying-type enum bounds guard.
    input.OnKeyAction(KeyCode::Unknown, true, false, KeyModifiers::Empty);
    input.OnKeyAction(static_cast<KeyCode>(999U), true, false, KeyModifiers::Empty);
    input.OnMouseButtonAction(MouseButton::Count, true, KeyModifiers::Empty);
    input.OnMouseButtonAction(static_cast<MouseButton>(250U), true, KeyModifiers::Empty);
    REQUIRE_FALSE(input.IsKeyDown(KeyCode::Unknown));
    REQUIRE_FALSE(input.WasKeyPressed(KeyCode::Unknown));
    REQUIRE_FALSE(input.IsKeyDown(static_cast<KeyCode>(999U)));
    REQUIRE_FALSE(input.IsMouseButtonDown(MouseButton::Count));
    REQUIRE_FALSE(input.WasMouseButtonPressed(static_cast<MouseButton>(250U)));
    // NOLINTEND(clang-analyzer-optin.core.EnumCastOutOfRange)

    // Initial press sets Down + PressedThisFrame.
    input.OnKeyAction(KeyCode::A, true, false, KeyModifiers::Shift);
    REQUIRE(input.IsKeyDown(KeyCode::A));
    REQUIRE(input.WasKeyPressed(KeyCode::A));
    REQUIRE_FALSE(input.WasKeyReleased(KeyCode::A));
    REQUIRE(MJQ::Core::HasFlag(input.GetModifiers(), KeyModifiers::Shift));

    // Next frame clears edge flags while preserving Down; OS repeat must NOT set PressedThisFrame.
    input.BeginFrame();
    REQUIRE(input.IsKeyDown(KeyCode::A));
    REQUIRE_FALSE(input.WasKeyPressed(KeyCode::A));
    input.OnKeyAction(KeyCode::A, true, true, KeyModifiers::Shift);
    REQUIRE(input.IsKeyDown(KeyCode::A));
    REQUIRE_FALSE(input.WasKeyPressed(KeyCode::A));

    // Sub-frame Press -> Release -> Press converges to Down=true, Pressed=true, Released=true.
    input.BeginFrame();
    input.OnKeyAction(KeyCode::DeleteKey, true, false, KeyModifiers::Empty);
    input.OnKeyAction(KeyCode::DeleteKey, false, false, KeyModifiers::Empty);
    input.OnKeyAction(KeyCode::DeleteKey, true, false, KeyModifiers::Empty);
    REQUIRE(input.IsKeyDown(KeyCode::DeleteKey));
    REQUIRE(input.WasKeyPressed(KeyCode::DeleteKey));
    REQUIRE(input.WasKeyReleased(KeyCode::DeleteKey));

    // Focus loss releases held keys/buttons with ReleasedThisFrame and clears modifiers.
    input.OnMouseButtonAction(MouseButton::Left, true, KeyModifiers::Control);
    input.BeginFrame();
    input.OnFocusLost();
    REQUIRE_FALSE(input.IsKeyDown(KeyCode::A));
    REQUIRE(input.WasKeyReleased(KeyCode::A));
    REQUIRE_FALSE(input.IsMouseButtonDown(MouseButton::Left));
    REQUIRE(input.WasMouseButtonReleased(MouseButton::Left));
    REQUIRE(input.GetModifiers() == KeyModifiers::Empty);
}

TEST_CASE("InputState cursor anchor suppression and delta accumulation", "[Platform][Input]")
{
    using namespace MJQ::Platform;
    InputState input;

    // First sample establishes anchor with zero delta.
    input.OnCursorMoved(100.0, 200.0);
    REQUIRE(input.GetMousePosition().x == Catch::Approx(100.0F));
    REQUIRE(input.GetMousePosition().y == Catch::Approx(200.0F));
    REQUIRE(input.GetMouseDelta().x == Catch::Approx(0.0F));
    REQUIRE(input.GetMouseDelta().y == Catch::Approx(0.0F));

    // Multiple callbacks in the same frame accumulate deltas.
    input.OnCursorMoved(112.0, 195.0);
    input.OnCursorMoved(120.0, 205.0);
    REQUIRE(input.GetMouseDelta().x == Catch::Approx(20.0F));
    REQUIRE(input.GetMouseDelta().y == Catch::Approx(5.0F));

    // Scroll accumulates and resets on BeginFrame().
    input.OnScroll(1.5, -2.0);
    input.OnScroll(-0.5, 0.5);
    REQUIRE(input.GetScrollDelta().x == Catch::Approx(1.0F));
    REQUIRE(input.GetScrollDelta().y == Catch::Approx(-1.5F));

    input.BeginFrame();
    REQUIRE(input.GetMouseDelta().x == Catch::Approx(0.0F));
    REQUIRE(input.GetScrollDelta().y == Catch::Approx(0.0F));

    // OnFocusLost releases held keys/buttons and clears cursor delta anchor.
    input.OnKeyAction(KeyCode::W, true, false, KeyModifiers::Control);
    input.OnCursorMoved(10.0, 20.0);
    input.OnFocusLost();
    REQUIRE_FALSE(input.IsKeyDown(KeyCode::W));
    REQUIRE(input.WasKeyReleased(KeyCode::W));
    input.OnCursorMoved(400.0, 300.0);
    REQUIRE(input.GetMouseDelta().x == Catch::Approx(0.0F));
    REQUIRE(input.GetMouseDelta().y == Catch::Approx(0.0F));
    REQUIRE(input.GetMousePosition().x == Catch::Approx(400.0F));
    REQUIRE(input.GetMousePosition().y == Catch::Approx(300.0F));

    // ResetCursorDeltaAnchor suppresses jump after refocus or CursorMode change.
    input.ResetCursorDeltaAnchor();
    input.OnCursorMoved(500.0, 500.0);
    REQUIRE(input.GetMouseDelta().x == Catch::Approx(0.0F));
    REQUIRE(input.GetMouseDelta().y == Catch::Approx(0.0F));
    REQUIRE(input.GetMousePosition().x == Catch::Approx(500.0F));
}
