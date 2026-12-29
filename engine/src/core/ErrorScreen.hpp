#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/AccessibilityElement.hpp"

namespace haylen::platform {
struct Event;
}

namespace haylen::graphics {
class ScreenCanvas;
}

namespace haylen::text {
class FontFamily;
struct Style;
} // namespace haylen::text

namespace haylen::core {

class Engine;

// What the engine draws in place of the app once a script error stops it: the app and engine it ran on, the message, a source excerpt, the stack and the actions. Content taller than the screen scrolls with the mouse wheel, a drag, the arrow keys and the directional pad. C copies the report and R restarts the app, and in a recoverable app Escape, the east button and the back button of the platform go back to the app. Every action is a button too, the only way to reach it on touch devices. Gamepads and TV remotes move the focus between the buttons with the directional pad, or the arrow keys that TV remotes also send, and press the focused one with the south button or Enter, and the focus starts on going back in a recoverable app and on Restart otherwise. It draws with the renderer alone, so it keeps working when the UI is what failed, and hands screen readers its texts and its buttons as a dialog, whose buttons they press and focus as a click and the directional pad do.
class ErrorScreen final {
  public:
    enum class Action { Copy, Restart, Back, Close };

    // Whether the last copy of the report reached the clipboard, which a browser may refuse.
    enum class CopyState { Idle, Copied, Refused };

    // The last copy of the report, with the sentence of the system that says why it refused one.
    struct Copy {
        CopyState state = CopyState::Idle;
        std::string reason;
    };

    struct SourceLine {
        int number = 0;
        std::string text;
    };

    static constexpr std::string_view kTitle = "The app stopped with an error";

    // A resumable error came from code that runs again, so fixing it in development resumes the app.
    ErrorScreen(Engine& owner, core::AppError failure, bool resumable);

    [[nodiscard]] const core::AppError& getError() const noexcept {
        return error;
    }
    [[nodiscard]] bool isResumable() const noexcept {
        return canResume;
    }

    // The lines around the error line when the error points into a file of the app package, with tabs expanded to spaces.
    [[nodiscard]] const std::vector<SourceLine>& getExcerpt() const noexcept {
        return excerpt;
    }

    // The whole error as plain text, the way the log and the clipboard receive it.
    [[nodiscard]] const std::string& getReport() const noexcept {
        return report;
    }

    // The content scrolls from 0 at its top to the maximum the last frame measured, in design units like the buttons.
    [[nodiscard]] float getScroll() const noexcept {
        return scroll;
    }
    [[nodiscard]] float getMaxScroll() const noexcept {
        return maxScroll;
    }
    [[nodiscard]] const math::Rect2D& getCopyButton() const noexcept {
        return copyButton;
    }
    [[nodiscard]] const math::Rect2D& getRestartButton() const noexcept {
        return restartButton;
    }

    // The button that goes back to a recoverable app, empty when the app cannot go back.
    [[nodiscard]] const math::Rect2D& getBackButton() const noexcept {
        return backButton;
    }

    // The button that closes an app that another app launched, which starts again, empty for every other app.
    [[nodiscard]] const math::Rect2D& getCloseButton() const noexcept {
        return closeButton;
    }

    [[nodiscard]] Action getFocusedAction() const noexcept {
        return focused;
    }
    [[nodiscard]] CopyState getCopyState() const noexcept {
        return copy->state;
    }
    [[nodiscard]] std::string_view getCopyReason() const noexcept {
        return copy->reason;
    }

    void handleEvent(const platform::Event& event);

    // Reads the gamepads once per frame, since their buttons arrive as state rather than as events.
    void update();
    void render();

    void copyReport();
    void restartApp();
    void goBack();
    void closeApp();

  private:
    struct Drag {
        float pointer = 0.0F;
        float scroll = 0.0F;
    };

    // The texts of the content in the order a screen reader reads them.
    enum class Part : std::uint8_t { Title, Details, Message, Location, Excerpt, Stack };

    // The ids of the elements that screen readers read: the dialog, then its texts by `Part` and its buttons by `Action`.
    static constexpr std::uint64_t kDialogElement = 1;
    static constexpr std::uint64_t kFirstPartElement = 2;
    static constexpr std::size_t kPartCount = 6;
    static constexpr std::uint64_t kFirstActionElement = kFirstPartElement + kPartCount;
    static constexpr std::size_t kActionCount = 4;

    static constexpr int kExcerptRadius = 3;
    static constexpr std::size_t kTabWidth = 4;

    // Sizes are in points, which the screen turns into design units, so text keeps its physical size whatever the design resolution of the app.
    static constexpr float kMargin = 28.0F;
    static constexpr float kGap = 18.0F;
    static constexpr float kPadding = 12.0F;
    static constexpr float kTitleSize = 26.0F;
    static constexpr float kMessageSize = 19.0F;
    static constexpr float kBodySize = 15.0F;
    static constexpr float kSmallSize = 13.0F;
    static constexpr float kButtonHeight = 42.0F;
    static constexpr float kLineStep = 40.0F;

    static constexpr math::Color kBackgroundColor = math::Color::fromHex(0xFF161925U);
    static constexpr math::Color kPanelColor = math::Color::fromHex(0xFF202432U);
    static constexpr math::Color kHighlightColor = math::Color::fromHex(0x38FF6B6BU);
    static constexpr math::Color kTitleColor = math::Color::fromHex(0xFFFF6B6BU);
    static constexpr math::Color kTextColor = math::Color::fromHex(0xFFECEEF4U);
    static constexpr math::Color kCodeColor = math::Color::fromHex(0xFFC9CFDCU);
    static constexpr math::Color kMutedColor = math::Color::fromHex(0xFF8D96ABU);
    static constexpr math::Color kAccentColor = math::Color::fromHex(0xFFF5C26BU);
    static constexpr math::Color kButtonColor = math::Color::fromHex(0xFF2E3447U);
    static constexpr math::Color kKeyColor = math::Color::fromHex(0xFF454D66U);

    [[nodiscard]] static std::string expandTabs(std::string_view text);
    [[nodiscard]] std::vector<SourceLine> readExcerpt() const;
    [[nodiscard]] std::string getDetails() const;
    [[nodiscard]] std::string getLocation() const;
    [[nodiscard]] std::string getExcerptText() const;
    [[nodiscard]] std::string_view getCopyLabel() const noexcept;
    [[nodiscard]] std::string buildReport() const;
    [[nodiscard]] bool isTouchDevice() const;
    [[nodiscard]] bool isGamepadDriven() const;
    [[nodiscard]] bool isInDevelopment() const;
    [[nodiscard]] bool isShown(Action action) const;

    // Design units per point, from the pixel density of the window and the scale of the viewport.
    [[nodiscard]] float getUnit() const;
    [[nodiscard]] math::Vec2 toCanvas(math::Vec2 framebufferPoint) const;

    void handleKey(const platform::Event& event);
    void pressFocus(const platform::Event& event);
    void moveFocus(int step);
    void run(Action action);
    void handleTouch(const platform::Event& event);
    [[nodiscard]] std::optional<Action> findButton(math::Vec2 point) const;
    void press(math::Vec2 point);
    void drag(math::Vec2 point);
    void release(math::Vec2 point);
    void scrollBy(float amount);
    void performAccessibility();
    void publishAccessibility(const math::Rect2D& content);
    void describe(std::size_t index, std::uint64_t id, const math::Rect2D& bounds, platform::AccessibilityElement::Role role, std::string_view label, std::string_view value);
    [[nodiscard]] math::Rect2D toFramebuffer(const math::Rect2D& bounds) const;

    float drawLine(graphics::ScreenCanvas& canvas, text::FontFamily& family, std::string_view text, math::Vec2 position, const text::Style& style) const;
    [[nodiscard]] float drawContent(graphics::ScreenCanvas& canvas, text::FontFamily& family, math::Vec2 origin, float width, float unit);
    [[nodiscard]] float drawExcerpt(graphics::ScreenCanvas& canvas, text::FontFamily& family, math::Vec2 origin, float width, float unit) const;
    [[nodiscard]] float drawStack(graphics::ScreenCanvas& canvas, text::FontFamily& family, math::Vec2 origin, float unit) const;
    [[nodiscard]] float drawFooter(graphics::ScreenCanvas& canvas, text::FontFamily& family, const math::Rect2D& area, float unit);
    void drawAction(graphics::ScreenCanvas& canvas, text::FontFamily& family, const math::Rect2D& button, Action action, std::string_view key, std::string_view label, float unit) const;
    [[nodiscard]] float getKeyWidth(text::FontFamily& family, std::string_view key, float unit) const;
    [[nodiscard]] float getActionWidth(text::FontFamily& family, std::string_view key, std::string_view label, float unit) const;

    Engine& engine;
    core::AppError error;
    std::vector<SourceLine> excerpt;
    std::string report;
    float scroll = 0.0F;
    float maxScroll = 0.0F;
    float page = 0.0F;
    std::optional<Drag> dragging;
    std::optional<Action> pressed;
    std::optional<std::uint64_t> finger;
    math::Rect2D copyButton{};
    math::Rect2D restartButton{};
    math::Rect2D backButton{};
    math::Rect2D closeButton{};
    Action focused;
    bool canResume = true;

    // Where each text of the content and each button showed in the last frame, in design units, empty for the ones it did not show.
    std::array<math::Rect2D, kPartCount> partBounds{};
    std::vector<platform::AccessibilityElement> elements;
    std::vector<platform::Accessibility::Request> requests;

    // The answer of the clipboard comes at a later frame, which may come after the screen is gone.
    std::shared_ptr<Copy> copy = std::make_shared<Copy>();
};

} // namespace haylen::core
