#include "core/ErrorScreen.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <exception>
#include <memory>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Version.hpp"
#include "haylen/graphics/ScreenCanvas.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/HotReloadPlugin.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"

namespace haylen::core {

ErrorScreen::ErrorScreen(Engine& owner, core::AppError failure, bool resumable) : engine(owner), error(std::move(failure)), focused(owner.isRecoverable() ? Action::Back : Action::Restart), canResume(resumable) {
    excerpt = readExcerpt();
    report = buildReport();
}

std::string ErrorScreen::expandTabs(std::string_view text) {
    std::string expanded;
    std::size_t column = 0;
    for (const char character : text) {
        if (character == '\t') {
            const std::size_t spaces = kTabWidth - column % kTabWidth;
            expanded.append(spaces, ' ');
            column += spaces;
            continue;
        }

        if (character == '\r') {
            continue;
        }

        expanded.push_back(character);
        column = character == '\n' ? 0 : column + 1;
    }

    return expanded;
}

std::vector<ErrorScreen::SourceLine> ErrorScreen::readExcerpt() const {
    const std::string& file = error.getFile();
    io::Package& package = engine.getPackage();

    // A protected release holds its modules as bytecode, whose source text no package keeps.
    if (file.empty() || error.getLine() <= 0 || !package.exists(file) || package.isModuleBytecode(file)) {
        return {};
    }

    // The screen explains an error that already happened, so a package that cannot be read now only costs it the excerpt.
    std::string source;
    try {
        source = package.readText(file);
    } catch (const std::exception& exception) {
        Log::warning("The error screen shows no source excerpt, because \"{}\" could not be read: {}", file, ExceptionText::describe(exception));
        return {};
    }

    std::vector<SourceLine> lines;
    const int first = std::max(1, error.getLine() - kExcerptRadius);
    const int last = error.getLine() + kExcerptRadius;
    int number = 1;
    for (std::size_t start = 0; start < source.size() && number <= last; ++number) {
        const std::size_t end = std::min(source.find('\n', start), source.size());
        if (number >= first) {
            lines.push_back({.number = number, .text = expandTabs(std::string_view(source).substr(start, end - start))});
        }

        start = end + 1;
    }

    if (lines.empty() || lines.back().number < error.getLine()) {
        return {};
    }

    return lines;
}

std::string ErrorScreen::getDetails() const {
    const AppConfig& config = engine.getConfig();
    return config.name + " " + config.version + " · " + std::string(engine.getPlatformName()) + " · Haylen " + std::string(Version::kString);
}

std::string ErrorScreen::getLocation() const {
    return "File \"" + error.getFile() + "\", line " + std::to_string(error.getLine());
}

// The lines of the excerpt with their numbers right-aligned, where the error line starts with a marker.
std::string ErrorScreen::getExcerptText() const {
    std::string text;
    const std::size_t width = std::to_string(excerpt.back().number).size();
    for (const SourceLine& line : excerpt) {
        const std::string number = std::to_string(line.number);
        if (!text.empty()) {
            text += "\n";
        }

        text += std::string(line.number == error.getLine() ? "> " : "  ") + std::string(width - number.size(), ' ') + number;
        if (!line.text.empty()) {
            text += "  " + line.text;
        }
    }

    return text;
}

std::string ErrorScreen::buildReport() const {
    std::string text = std::string(kTitle) + "\n" + getDetails() + "\n\n" + expandTabs(error.getMessage());
    if (!error.getFile().empty()) {
        text += "\n" + getLocation();
    }

    if (!excerpt.empty()) {
        text += "\n\n" + getExcerptText();
    }

    if (!error.getFrames().empty()) {
        text += "\n\nStack\n" + error.getTraceback();
    }

    return text;
}

bool ErrorScreen::isTouchDevice() const {
    using Kind = platform::SystemInfo::DeviceKind;
    const Kind kind = engine.getSystem().getInfo().deviceKind;
    const bool touched = kind == Kind::Phone || kind == Kind::Tablet || kind == Kind::Watch || kind == Kind::Car || kind == Kind::Headset;
    return touched || engine.getService<input::Input>().getLastDevice() == input::InputDevice::Touch;
}

// A gamepad drives the screen once it was the last device, and on TVs, which have no pointer, from the start.
bool ErrorScreen::isGamepadDriven() const {
    return engine.getService<input::Input>().getLastDevice() == input::InputDevice::Gamepad || !engine.getWindow().hasPointerDevice();
}

// The screen shows going back only in a recoverable app and closing only in an app that another app launched.
bool ErrorScreen::isShown(Action action) const {
    switch (action) {
    case Action::Back:
        return engine.isRecoverable();
    case Action::Close:
        return engine.isLaunched();
    case Action::Copy:
    case Action::Restart:
        break;
    }

    return true;
}

bool ErrorScreen::isInDevelopment() const {
    const auto* hotReload = engine.findService<platform::HotReloadPlugin>();
    return hotReload != nullptr && hotReload->isActive();
}

float ErrorScreen::getUnit() const {
    return engine.getWindow().getPixelDensity() / engine.getService<graphics::Viewport>().getPixelsPerUnit().y;
}

math::Vec2 ErrorScreen::toCanvas(math::Vec2 framebufferPoint) const {
    return engine.getService<graphics::Viewport>().toDesign(framebufferPoint);
}

void ErrorScreen::copyReport() {
    // clang-format off
    engine.getSystem().writeClipboard(report, [last = std::weak_ptr<Copy>(copy)](const platform::SystemAnswer& answer) {
        const bool copied = answer.state == platform::SystemAnswer::State::Granted;
        if (!copied) {
            Log::warning("The report of the error stays off the clipboard. {}", answer.message);
        }

        if (const std::shared_ptr<Copy> alive = last.lock()) {
            alive->state = copied ? CopyState::Copied : CopyState::Refused;
            alive->reason = copied ? std::string() : answer.message;
        }
    });
    // clang-format on
}

std::string_view ErrorScreen::getCopyLabel() const noexcept {
    switch (copy->state) {
    case CopyState::Copied:
        return "Report copied";
    case CopyState::Refused:
        return "Copy refused";
    case CopyState::Idle:
        break;
    }

    return "Copy report";
}

void ErrorScreen::restartApp() {
    engine.requestRestart();
}

void ErrorScreen::goBack() {
    if (engine.isRecoverable()) {
        engine.recover();
    }
}

// A launched app quits, which starts the app that launched it again.
void ErrorScreen::closeApp() {
    if (engine.isLaunched()) {
        engine.quit();
    }
}

void ErrorScreen::run(Action action) {
    switch (action) {
    case Action::Copy:
        copyReport();
        break;
    case Action::Restart:
        restartApp();
        break;
    case Action::Back:
        goBack();
        break;
    case Action::Close:
        closeApp();
        break;
    }
}

// The focus moves along the buttons in the order they show, which goes on with going back in a recoverable app and ends with closing a launched app.
void ErrorScreen::moveFocus(int step) {
    std::array<Action, 4> shown{Action::Copy, Action::Restart};
    std::size_t count = 2;
    if (engine.isRecoverable()) {
        shown[count++] = Action::Back;
    }

    if (engine.isLaunched()) {
        shown[count++] = Action::Close;
    }

    const auto end = shown.begin() + static_cast<std::ptrdiff_t>(count);
    const std::ptrdiff_t index = std::ranges::find(shown.begin(), end, focused) - shown.begin();
    const std::ptrdiff_t next = std::clamp<std::ptrdiff_t>(index + step, 0, static_cast<std::ptrdiff_t>(count) - 1);
    focused = shown[static_cast<std::size_t>(next)];
}

void ErrorScreen::scrollBy(float amount) {
    scroll = std::clamp(scroll + amount, 0.0F, maxScroll);
}

void ErrorScreen::handleKey(const platform::Event& event) {
    const float line = kLineStep * getUnit();
    switch (event.key) {
    case input::Key::C:
        if (!event.repeat) {
            copyReport();
        }

        break;
    case input::Key::R:
        if (!event.repeat) {
            restartApp();
        }

        break;
    case input::Key::Escape:
        if (!event.repeat) {
            goBack();
        }

        break;
    case input::Key::Q:
        if (!event.repeat) {
            closeApp();
        }

        break;
    case input::Key::Left:
    case input::Key::Right:
    case input::Key::Enter:
        pressFocus(event);
        break;
    case input::Key::Up:
        scrollBy(-line);
        break;
    case input::Key::Down:
        scrollBy(line);
        break;
    case input::Key::PageUp:
        scrollBy(-page);
        break;
    case input::Key::PageDown:
        scrollBy(page);
        break;
    case input::Key::Home:
        scroll = 0.0F;
        break;
    case input::Key::End:
        scroll = maxScroll;
        break;
    default:
        break;
    }
}

// The remote of a TV also reaches the app as arrow keys and Enter, which move and press the focus while it shows.
void ErrorScreen::pressFocus(const platform::Event& event) {
    if (!isGamepadDriven() || event.repeat) {
        return;
    }

    if (event.key == input::Key::Left) {
        moveFocus(-1);
    } else if (event.key == input::Key::Right) {
        moveFocus(1);
    } else {
        run(focused);
    }
}

std::optional<ErrorScreen::Action> ErrorScreen::findButton(math::Vec2 point) const {
    const std::array<std::pair<Action, const math::Rect2D*>, kActionCount> buttons{{{Action::Copy, &copyButton}, {Action::Restart, &restartButton}, {Action::Back, &backButton}, {Action::Close, &closeButton}}};
    for (const auto& [action, bounds] : buttons) {
        if (bounds->contains(point)) {
            return action;
        }
    }

    return std::nullopt;
}

// A press on a button holds it, and a press anywhere else starts a drag that scrolls the content.
void ErrorScreen::press(math::Vec2 point) {
    pressed = findButton(point);
    if (!pressed) {
        dragging = Drag{.pointer = point.y, .scroll = scroll};
    }
}

void ErrorScreen::drag(math::Vec2 point) {
    if (dragging) {
        scroll = std::clamp(dragging->scroll + dragging->pointer - point.y, 0.0F, maxScroll);
    }
}

// A button runs its action once the press that held it lifts over it, as buttons do, so a browser counts the lift of a finger as the input of the person that the clipboard waits for.
void ErrorScreen::release(math::Vec2 point) {
    const std::optional<Action> held = pressed;
    pressed.reset();
    dragging.reset();
    if (held && findButton(point) == held) {
        run(*held);
    }
}

// The first finger down presses and drags until it lifts, and the fingers that follow leave the screen alone.
void ErrorScreen::handleTouch(const platform::Event& event) {
    for (std::size_t index = 0; index < event.touchCount; ++index) {
        const platform::TouchPoint& touch = event.touches[index];
        if (event.type == platform::Event::Type::TouchBegan) {
            if (touch.changed && !finger) {
                finger = touch.id;
                press(toCanvas(touch.position));
            }

            continue;
        }

        if (touch.id != finger) {
            continue;
        }

        if (event.type == platform::Event::Type::TouchMoved) {
            drag(toCanvas(touch.position));
        } else if (event.type == platform::Event::Type::TouchEnded && touch.changed) {
            finger.reset();
            release(toCanvas(touch.position));
        } else if (touch.changed) {
            finger.reset();
            pressed.reset();
            dragging.reset();
        }
    }
}

// The actions of a screen reader reach the screen before the plugins start their frame, so the UI of the app that stopped never takes them.
void ErrorScreen::performAccessibility() {
    engine.getAccessibility().takeRequests(requests);
    for (const platform::Accessibility::Request& request : requests) {
        if (request.element < kFirstActionElement || request.element >= kFirstActionElement + kActionCount) {
            continue;
        }

        const auto action = static_cast<Action>(request.element - kFirstActionElement);
        if (!isShown(action)) {
            continue;
        }

        if (request.action == platform::AccessibilityElement::Activate) {
            run(action);
        } else if (request.action == platform::AccessibilityElement::Focus) {
            focused = action;
        }
    }
}

void ErrorScreen::update() {
    performAccessibility();

    const input::Input& input = engine.getService<input::Input>();
    const float line = kLineStep * getUnit();
    for (std::size_t index = 0; index < input::Input::kMaxGamepads; ++index) {
        if (input.isGamepadPressed(index, input::GamepadButton::DpadLeft)) {
            moveFocus(-1);
        }

        if (input.isGamepadPressed(index, input::GamepadButton::DpadRight)) {
            moveFocus(1);
        }

        if (input.isGamepadPressed(index, input::GamepadButton::DpadUp)) {
            scrollBy(-line);
        }

        if (input.isGamepadPressed(index, input::GamepadButton::DpadDown)) {
            scrollBy(line);
        }

        if (input.isGamepadPressed(index, input::GamepadButton::South)) {
            run(focused);
        }

        if (input.isGamepadPressed(index, input::GamepadButton::East)) {
            goBack();
        }
    }
}

// The pointer of a display that a plugin provides points at that display, which shows no error screen.
void ErrorScreen::handleEvent(const platform::Event& event) {
    if (event.isPointerOfProvidedDisplay()) {
        return;
    }

    switch (event.type) {
    case platform::Event::Type::KeyDown:
        handleKey(event);
        break;
    case platform::Event::Type::MouseScroll:
        // A trackpad moves the content by its points and a wheel by a line for each of its steps.
        scrollBy(-event.scroll.y * (event.preciseScroll ? 1.0F : kLineStep) * getUnit());
        break;
    case platform::Event::Type::Rotary:
        // The crown and the bezel of a watch move the content by a line for each of their steps, forward while they turn clockwise.
        scrollBy(event.rotation * kLineStep * getUnit());
        break;
    case platform::Event::Type::MouseDown:
        if (event.mouseButton == input::MouseButton::Left) {
            press(toCanvas(event.position));
        }

        break;
    case platform::Event::Type::MouseMove:
        drag(toCanvas(event.position));
        break;
    case platform::Event::Type::MouseUp:
        if (event.mouseButton == input::MouseButton::Left) {
            release(toCanvas(event.position));
        }

        break;
    case platform::Event::Type::TouchBegan:
    case platform::Event::Type::TouchMoved:
    case platform::Event::Type::TouchEnded:
    case platform::Event::Type::TouchCancelled:
        handleTouch(event);
        break;
    default:
        break;
    }
}

float ErrorScreen::drawLine(graphics::ScreenCanvas& canvas, text::FontFamily& family, std::string_view text, math::Vec2 position, const text::Style& style) const {
    canvas.drawText(family, text, position, style);
    return family.measure(text, style).y;
}

void ErrorScreen::render() {
    graphics::ScreenCanvas& canvas = engine.getScreenCanvas();
    text::FontFamily& family = *engine.getService<text::FontLibrary>().getEngineFamily();
    const float unit = getUnit();
    const math::Rect2D safe = engine.getService<graphics::Viewport>().getSafeRect().inset(math::Insets::uniform(kMargin * unit));

    canvas.begin({});
    canvas.drawRect(canvas.getBounds(), kBackgroundColor);

    // The footer keeps its place at the bottom, and the content scrolls in the area above it.
    const float footerTop = drawFooter(canvas, family, safe, unit);
    const math::Rect2D content = math::Rect2D::fromMinMax(safe.getMin(), {safe.getRight(), std::max(safe.y, footerTop - kGap * unit)});
    page = content.height;
    scroll = std::clamp(scroll, 0.0F, maxScroll);

    canvas.pushClip(content);
    const float height = drawContent(canvas, family, {content.x, content.y - scroll}, content.width, unit);
    canvas.popClip();
    maxScroll = std::max(0.0F, height - content.height);
    publishAccessibility(content);
}

// Each text records where it showed, which its element covers for screen readers.
float ErrorScreen::drawContent(graphics::ScreenCanvas& canvas, text::FontFamily& family, math::Vec2 origin, float width, float unit) {
    const float gap = kGap * unit;
    float y = origin.y;
    partBounds.fill({});

    const auto part = [this](Part which) -> math::Rect2D& { return partBounds[static_cast<std::size_t>(which)]; };
    float drawn = drawLine(canvas, family, kTitle, {origin.x, y}, {.size = kTitleSize * unit, .color = kTitleColor});
    part(Part::Title) = {origin.x, y, width, drawn};
    y += drawn + gap * 0.3F;

    drawn = drawLine(canvas, family, getDetails(), {origin.x, y}, {.size = kSmallSize * unit, .color = kMutedColor});
    part(Part::Details) = {origin.x, y, width, drawn};
    y += drawn + gap;

    drawn = drawLine(canvas, family, expandTabs(error.getMessage()), {origin.x, y}, {.size = kMessageSize * unit, .color = kTextColor, .maxWidth = width});
    part(Part::Message) = {origin.x, y, width, drawn};
    y += drawn + gap * 0.5F;

    if (!error.getFile().empty()) {
        drawn = drawLine(canvas, family, getLocation(), {origin.x, y}, {.size = kBodySize * unit, .color = kAccentColor});
        part(Part::Location) = {origin.x, y, width, drawn};
        y += drawn + gap;
    }

    if (!excerpt.empty()) {
        drawn = drawExcerpt(canvas, family, {origin.x, y}, width, unit);
        part(Part::Excerpt) = {origin.x, y, width, drawn};
        y += drawn + gap;
    }

    if (!error.getFrames().empty()) {
        drawn = drawStack(canvas, family, {origin.x, y}, unit);
        part(Part::Stack) = {origin.x, y, width, drawn};
        y += drawn;
    }

    return y - origin.y;
}

math::Rect2D ErrorScreen::toFramebuffer(const math::Rect2D& bounds) const {
    const graphics::Viewport& viewport = engine.getService<graphics::Viewport>();
    return math::Rect2D::fromMinMax(viewport.toFramebuffer(bounds.getMin()), viewport.toFramebuffer(bounds.getMax()));
}

void ErrorScreen::describe(std::size_t index, std::uint64_t id, const math::Rect2D& bounds, platform::AccessibilityElement::Role role, std::string_view label, std::string_view value) {
    if (index == elements.size()) {
        elements.emplace_back();
    }

    platform::AccessibilityElement& element = elements[index];
    element.id = id;
    element.parent = id == kDialogElement ? 0 : kDialogElement;
    element.bounds = bounds;
    element.box = bounds;
    element.role = role;
    element.label = label;
    element.value = value;
    element.hint.clear();
    element.states = 0;
    element.actions = 0;
    if (role == platform::AccessibilityElement::Role::Button) {
        element.actions = platform::AccessibilityElement::Focus | platform::AccessibilityElement::Activate;
    }
}

// The texts of the content cover only what the scrolling area shows of them, and a text scrolled out of sight is a line without area on the nearest edge of the area, which a screen reader still moves to.
void ErrorScreen::publishAccessibility(const math::Rect2D& content) {
    platform::Accessibility& accessibility = engine.getAccessibility();
    if (!accessibility.isTreeWanted()) {
        return;
    }

    using Role = platform::AccessibilityElement::Role;
    const math::Vec2 framebuffer = engine.getWindow().getFramebufferSize();
    std::size_t count = 0;
    describe(count++, kDialogElement, {0.0F, 0.0F, framebuffer.x, framebuffer.y}, Role::Dialog, kTitle, {});

    const std::array<std::pair<Role, std::string>, kPartCount> parts{{
        {Role::Heading, std::string(kTitle)},
        {Role::Text, getDetails()},
        {Role::Text, expandTabs(error.getMessage())},
        {Role::Text, getLocation()},
        {Role::Text, excerpt.empty() ? std::string() : getExcerptText()},
        {Role::Text, "Stack"},
    }};

    for (std::size_t index = 0; index < kPartCount; ++index) {
        const math::Rect2D& bounds = partBounds[index];
        if (bounds.isEmpty()) {
            continue;
        }

        const math::Rect2D shown = math::Rect2D::fromMinMax(content.clamp(bounds.getMin()), content.clamp(bounds.getMax()));
        const bool stack = static_cast<Part>(index) == Part::Stack;
        describe(count++, kFirstPartElement + index, toFramebuffer(shown), parts[index].first, parts[index].second, stack ? error.getTraceback() : std::string());
    }

    const std::array<std::pair<Action, const math::Rect2D*>, kActionCount> buttons{{{Action::Copy, &copyButton}, {Action::Restart, &restartButton}, {Action::Back, &backButton}, {Action::Close, &closeButton}}};
    const std::array<std::string_view, kActionCount> labels{getCopyLabel(), "Restart app", "Back to the app", "Close app"};
    const std::uint64_t focusedElement = isGamepadDriven() ? kFirstActionElement + static_cast<std::size_t>(focused) : 0;
    for (std::size_t index = 0; index < kActionCount; ++index) {
        if (!isShown(buttons[index].first)) {
            continue;
        }

        const std::uint64_t id = kFirstActionElement + index;
        describe(count, id, toFramebuffer(*buttons[index].second), Role::Button, labels[index], {});
        if (buttons[index].first == Action::Copy) {
            elements[count].hint = copy->reason;
        }

        if (id == focusedElement) {
            elements[count].states = platform::AccessibilityElement::Focused;
        }

        ++count;
    }

    elements.resize(count);
    accessibility.publish(elements, focusedElement);
}

// Line numbers sit right-aligned in a column of their own, so the code starts at the same place on every line, and the error line is highlighted.
float ErrorScreen::drawExcerpt(graphics::ScreenCanvas& canvas, text::FontFamily& family, math::Vec2 origin, float width, float unit) const {
    const text::Style code{.size = kBodySize * unit, .color = kCodeColor};
    const float padding = kPadding * unit;
    const float lineHeight = family.getFaces().regular->getLineHeight(code.size) * code.lineSpacing;
    const float numberWidth = family.measure(std::to_string(excerpt.back().number), code).x;
    const float codeX = origin.x + padding * 2.5F + numberWidth;
    const float height = lineHeight * static_cast<float>(excerpt.size()) + padding * 2.0F;
    canvas.drawRect({origin.x, origin.y, width, height}, kPanelColor);

    float y = origin.y + padding;
    for (const SourceLine& line : excerpt) {
        const bool failing = line.number == error.getLine();
        if (failing) {
            canvas.drawRect({origin.x, y, width, lineHeight}, kHighlightColor);
        }

        text::Style numberStyle = code;
        numberStyle.color = failing ? kTitleColor : kMutedColor;
        const std::string number = std::to_string(line.number);
        const float numberX = origin.x + padding + numberWidth - family.measure(number, numberStyle).x;
        canvas.drawText(family, number, {numberX, y}, numberStyle);
        canvas.drawText(family, line.text, {codeX, y}, code);
        y += lineHeight;
    }

    return height;
}

// The stack shows the location of every frame in one column and the function in the next, innermost first.
float ErrorScreen::drawStack(graphics::ScreenCanvas& canvas, text::FontFamily& family, math::Vec2 origin, float unit) const {
    const text::Style heading{.size = kSmallSize * unit, .color = kMutedColor};
    const text::Style location{.size = kBodySize * unit, .color = kTextColor};
    const text::Style function{.size = kBodySize * unit, .color = kMutedColor};
    const float lineHeight = family.getFaces().regular->getLineHeight(location.size) * location.lineSpacing;

    float y = origin.y + drawLine(canvas, family, "Stack", origin, heading) + kGap * unit * 0.4F;
    float columnWidth = 0.0F;
    for (const core::AppError::Frame& frame : error.getFrames()) {
        columnWidth = std::max(columnWidth, family.measure(frame.getLocation(), location).x);
    }

    const float functionX = origin.x + columnWidth + kGap * unit;
    for (const core::AppError::Frame& frame : error.getFrames()) {
        canvas.drawText(family, frame.getLocation(), {origin.x, y}, location);
        canvas.drawText(family, frame.function, {functionX, y}, function);
        y += lineHeight;
    }

    return y - origin.y;
}

// Keyboards see the key of each action in front of its label, touch devices get plain buttons, and gamepads see the focused button outlined. Every button answers to a click or a tap.
void ErrorScreen::drawAction(graphics::ScreenCanvas& canvas, text::FontFamily& family, const math::Rect2D& button, Action action, std::string_view key, std::string_view label, float unit) const {
    const text::Style style{.size = kBodySize * unit, .color = kTextColor};
    const float padding = kPadding * unit;
    const float keyWidth = getKeyWidth(family, key, unit);
    canvas.drawRect(button, kButtonColor);

    if (isGamepadDriven() && action == focused) {
        canvas.drawRectOutline(button, std::max(2.0F, 2.0F * unit), kAccentColor);
    }

    float x = button.x + padding;
    const float textY = button.y + (button.height - family.measure(label, style).y) * 0.5F;
    if (keyWidth > 0.0F) {
        const float keySize = button.height - padding;
        canvas.drawRect({x - padding * 0.4F, button.y + padding * 0.5F, keyWidth - padding * 0.4F, keySize}, kKeyColor);
        canvas.drawText(family, key, {x + padding * 0.2F, textY}, style);
        x += keyWidth;
    }

    canvas.drawText(family, label, {x, textY}, style);
}

// Only keyboards see the key of an action.
float ErrorScreen::getKeyWidth(text::FontFamily& family, std::string_view key, float unit) const {
    const bool keyboard = !isGamepadDriven() && !isTouchDevice();
    return keyboard ? family.measure(key, {.size = kBodySize * unit, .color = kTextColor}).x + kPadding * unit * 1.6F : 0.0F;
}

float ErrorScreen::getActionWidth(text::FontFamily& family, std::string_view key, std::string_view label, float unit) const {
    return getKeyWidth(family, key, unit) + family.measure(label, {.size = kBodySize * unit, .color = kTextColor}).x + kPadding * unit * 2.0F;
}

float ErrorScreen::drawFooter(graphics::ScreenCanvas& canvas, text::FontFamily& family, const math::Rect2D& area, float unit) {
    struct Button {
        Action action;
        std::string_view key;
        std::string_view label;
        math::Rect2D* bounds;
    };

    const float gap = kGap * unit;
    const float rowHeight = (kButtonHeight + kGap) * unit;
    const std::array<Button, kActionCount> buttons{{
        {Action::Copy, "C", getCopyLabel(), &copyButton},
        {Action::Restart, "R", "Restart app", &restartButton},
        {Action::Back, "Esc", "Back to the app", &backButton},
        {Action::Close, "Q", "Close app", &closeButton},
    }};

    // The buttons wrap into rows on a screen too narrow for all of them, such as a phone held upright, and the last row stands on the bottom of the area.
    math::Vec2 place;
    for (const Button& button : buttons) {
        const float width = isShown(button.action) ? getActionWidth(family, button.key, button.label, unit) : 0.0F;
        if (width > 0.0F && place.x > 0.0F && place.x + width > area.width) {
            place = {0.0F, place.y + rowHeight};
        }

        *button.bounds = width > 0.0F ? math::Rect2D{place.x, place.y, width, kButtonHeight * unit} : math::Rect2D{};
        place.x += width > 0.0F ? width + gap : 0.0F;
    }

    const float buttonsTop = area.getBottom() - kButtonHeight * unit - place.y;
    for (const Button& button : buttons) {
        if (isShown(button.action)) {
            button.bounds->x += area.x;
            button.bounds->y += buttonsTop;
            drawAction(canvas, family, *button.bounds, button.action, button.key, button.label, unit);
        }
    }

    float top = buttonsTop - gap;
    if (!copy->reason.empty()) {
        const text::Style reason{.size = kSmallSize * unit, .color = kMutedColor, .maxWidth = area.width};
        top -= family.measure(copy->reason, reason).y;
        canvas.drawText(family, copy->reason, {area.x, top}, reason);
        top -= gap * 0.6F;
    }

    if (isInDevelopment()) {
        const text::Style hint{.size = kSmallSize * unit, .color = kMutedColor};
        const std::string_view text = canResume ? "Save a fix to resume the app." : "Saving a file of the app restarts it.";
        top -= family.measure(text, hint).y;
        canvas.drawText(family, text, {area.x, top}, hint);
        top -= gap * 0.6F;
    }

    canvas.drawLine({area.x, top}, {area.getRight(), top}, std::max(1.0F, unit), kButtonColor);
    return top;
}

} // namespace haylen::core
