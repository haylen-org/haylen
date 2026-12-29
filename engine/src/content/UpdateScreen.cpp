#include "content/UpdateScreen.hpp"

#include <algorithm>
#include <cstddef>
#include <string>

#include "haylen/content/ContentManager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/ScreenCanvas.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"

namespace haylen::content {

UpdateScreen::UpdateScreen(core::Engine& owner) : engine(owner), content(owner.getContent()), texts(owner) {}

bool UpdateScreen::canQuit() const {
    return engine.getWindow().canQuit();
}

bool UpdateScreen::hasFailed() const {
    return content.getStatus() == ContentManager::Status::Failed;
}

float UpdateScreen::getUnit() const {
    return engine.getWindow().getPixelDensity() / engine.getService<graphics::Viewport>().getPixelsPerUnit().y;
}

math::Color UpdateScreen::getTextColor() const {
    const math::Color background = engine.getConfig().splash.background;
    const float luminance = 0.299F * background.r + 0.587F * background.g + 0.114F * background.b;
    return luminance > 0.6F ? math::Color::fromHex(0xFF1B1F2AU) : math::Color::fromHex(0xFFF2F4F8U);
}

void UpdateScreen::render() {
    graphics::ScreenCanvas& canvas = engine.getScreenCanvas();
    text::FontFamily& family = *engine.getService<text::FontLibrary>().getEngineFamily();
    const float unit = getUnit();
    const math::Rect2D safe = engine.getService<graphics::Viewport>().getSafeRect();
    const math::Color textColor = getTextColor();
    const math::Vec2 center = safe.getCenter();

    canvas.begin({});
    canvas.drawRect(canvas.getBounds(), engine.getConfig().splash.background);

    float y = center.y - (kTitleSize + kGap * 2.0F) * unit;
    const text::Style title{.size = kTitleSize * unit, .color = textColor, .align = text::Alignment::Center};
    canvas.drawText(family, engine.getConfig().name, {center.x, y}, title);
    y += family.getFaces().regular->getLineHeight(title.size) + kGap * unit;

    const float barWidth = std::min(kBarWidth * unit, safe.width - kMargin * 2.0F * unit);
    const math::Rect2D bar{center.x - barWidth * 0.5F, y, barWidth, kBarHeight * unit};
    const ContentManager::Progress& progress = content.getProgress();
    const float fraction = progress.totalBytes == 0 ? 0.0F : static_cast<float>(progress.receivedBytes) / static_cast<float>(progress.totalBytes);
    if (!hasFailed()) {
        canvas.drawProgress(bar, fraction, kTrackColor, kBarColor);
    }

    y = bar.getBottom() + kGap * unit;

    const text::Style status{.size = kBodySize * unit, .color = hasFailed() ? kErrorColor : textColor, .align = text::Alignment::Center, .maxWidth = safe.width - kMargin * 2.0F * unit};
    const std::string statusText = getStatus();
    canvas.drawText(family, statusText, {center.x, y}, status);
    y += family.measure(statusText, status).y + kGap * 1.5F * unit;

    retryButton = {};
    quitButton = {};

    if (!hasFailed()) {
        return;
    }

    // The buttons stand side by side around the center, each as wide as its label in the language of the app needs.
    const std::string retryLabel = texts.get(UpdateTexts::Id::TryAgain);
    const float retryWidth = getButtonWidth(family, retryLabel, unit);
    const float height = kButtonHeight * unit;
    if (!canQuit()) {
        retryButton = {center.x - retryWidth * 0.5F, y, retryWidth, height};
        drawButton(canvas, family, retryButton, retryLabel, Action::Retry, unit);
        return;
    }

    const std::string quitLabel = texts.get(UpdateTexts::Id::Quit);
    const float quitWidth = getButtonWidth(family, quitLabel, unit);
    retryButton = {center.x - (retryWidth + kGap * unit + quitWidth) * 0.5F, y, retryWidth, height};
    quitButton = {retryButton.getRight() + kGap * unit, y, quitWidth, height};
    drawButton(canvas, family, retryButton, retryLabel, Action::Retry, unit);
    drawButton(canvas, family, quitButton, quitLabel, Action::Quit, unit);
}

float UpdateScreen::getButtonWidth(text::FontFamily& family, std::string_view label, float unit) {
    return std::max(family.measure(label, {.size = kBodySize * unit}).x + kGap * 2.0F * unit, kButtonWidth * unit);
}

void UpdateScreen::drawButton(graphics::ScreenCanvas& canvas, text::FontFamily& family, const math::Rect2D& button, std::string_view label, Action action, float unit) const {
    const text::Style style{.size = kBodySize * unit, .color = math::Color::fromHex(0xFFF2F4F8U)};
    const math::Vec2 size = family.measure(label, style);
    canvas.drawPanel({.bounds = button, .radius = kButtonRadius * unit, .color = kButtonColor, .borderWidth = action == focused ? std::max(2.0F, 2.0F * unit) : 0.0F, .borderColor = kBarColor});
    canvas.drawText(family, label, {button.x + (button.width - size.x) * 0.5F, button.y + (button.height - size.y) * 0.5F}, style);
}

void UpdateScreen::run(Action action) {
    if (!hasFailed()) {
        return;
    }

    if (action == Action::Retry) {
        content.retry();
    } else if (canQuit()) {
        engine.quit(1);
    }
}

void UpdateScreen::moveFocus() {
    focused = focused == Action::Retry && canQuit() ? Action::Quit : Action::Retry;
}

void UpdateScreen::press(math::Vec2 point) {
    if (retryButton.contains(point)) {
        run(Action::Retry);
    } else if (quitButton.contains(point)) {
        run(Action::Quit);
    }
}

void UpdateScreen::handleEvent(const platform::Event& event) {
    switch (event.type) {
    case platform::Event::Type::KeyDown:
        if (event.repeat) {
            break;
        }

        if (event.key == input::Key::Left || event.key == input::Key::Right || event.key == input::Key::Tab) {
            moveFocus();
        } else if (event.key == input::Key::Enter || event.key == input::Key::Space) {
            run(focused);
        } else if (event.key == input::Key::R) {
            run(Action::Retry);
        }

        break;
    case platform::Event::Type::MouseDown:
        if (event.mouseButton == input::MouseButton::Left) {
            press(engine.getService<graphics::Viewport>().toDesign(event.position));
        }

        break;
    case platform::Event::Type::TouchBegan:
        for (std::size_t index = 0; index < event.touchCount; ++index) {
            if (event.touches[index].changed) {
                press(engine.getService<graphics::Viewport>().toDesign(event.touches[index].position));
            }
        }

        break;
    default:
        break;
    }
}

void UpdateScreen::update() {
    const input::Input& input = engine.getService<input::Input>();
    for (std::size_t index = 0; index < input::Input::kMaxGamepads; ++index) {
        if (input.isGamepadPressed(index, input::GamepadButton::DpadLeft) || input.isGamepadPressed(index, input::GamepadButton::DpadRight)) {
            moveFocus();
        }

        if (input.isGamepadPressed(index, input::GamepadButton::South)) {
            run(focused);
        }
    }
}

} // namespace haylen::content
