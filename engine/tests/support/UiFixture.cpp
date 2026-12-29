#include "support/UiFixture.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/ui/Backend.hpp"

namespace haylen::test {

UiFixture::UiFixture(std::map<std::string, std::string> files) : UiFixture(std::make_unique<EngineFixture>(std::move(files))) {}

UiFixture::UiFixture(std::unique_ptr<EngineFixture> engineFixture) : fixture(std::move(engineFixture)) {
    // clang-format off
    connection = getUi().events.connect([this](ui::Gui&, const ui::NodeEvent& event) {
        events.push_back(RecordedEvent::record(event));
    });
    // clang-format on
}

ui::Ui& UiFixture::getUi() {
    return getEngine().getService<ui::Ui>();
}

std::shared_ptr<ui::Gui> UiFixture::mount(const std::string& json, ui::Placement placement, int layer) {
    std::shared_ptr<ui::Gui> gui = getUi().createGui(core::Json::parse(json), placement);
    getUi().mount(gui, {.layer = layer});
    frames();
    return gui;
}

void UiFixture::frames(int count) {
    fixture->frames(count);
}

float UiFixture::getMetric(ui::Theme::Metric role) {
    return getUi().getTheme().getMetric(role);
}

int UiFixture::getTransitionFrames() {
    return static_cast<int>(getMetric(ui::Theme::Metric::TransitionDuration) * 60.0F) + 3;
}

std::string UiFixture::labels(int count) {
    std::string list;
    for (int index = 1; index <= count; ++index) {
        list += (index > 1 ? ", " : "") + std::string(R"({"kind": "label", "text": "Line )") + std::to_string(index) + R"("})";
    }

    return list;
}

ui::DrawListPlayer::Drawn UiFixture::inspect(ui::Ui& ui) {
    return ui.getBackend().inspect();
}

bool UiFixture::hasClip(ui::Ui& ui, const math::Rect2D& area, float tolerance) {
    const ui::DrawListPlayer::Drawn drawn = inspect(ui);
    for (const math::Rect2D& clip : drawn.clips) {
        const bool near = std::fabs(clip.x - area.x) <= tolerance && std::fabs(clip.y - area.y) <= tolerance && std::fabs(clip.getRight() - area.getRight()) <= tolerance && std::fabs(clip.getBottom() - area.getBottom()) <= tolerance;
        if (near) {
            return true;
        }
    }

    return false;
}

ui::DrawListPlayer::DrawnText UiFixture::findDrawnText(ui::Ui& ui, std::string_view content) {
    const ui::DrawListPlayer::Drawn drawn = inspect(ui);
    for (const ui::DrawListPlayer::DrawnText& text : drawn.texts) {
        if (text.content == content) {
            return text;
        }
    }

    throw std::logic_error("The UI drew no text with the content.");
}

void UiFixture::pointer(platform::Event::Type type, math::Vec2 point, input::MouseButton pressed, input::KeyModifiers modifiers) {
    platform::Event event;
    event.type = type;
    event.modifiers = modifiers;
    event.mouseButton = pressed;
    event.position = getEngine().getService<graphics::Viewport>().toFramebuffer(point + getEngine().getService<graphics::Viewport>().getVisibleRect().getMin());
    fixture->handleEvent(event);
}

void UiFixture::touch(platform::Event::Type type, std::uint64_t id, math::Vec2 point, bool fromPen, std::uint64_t time) {
    platform::Event event;
    event.type = type;
    event.time = time;
    event.touchCount = 1;
    event.touches[0] = {.id = id, .position = getEngine().getService<graphics::Viewport>().toFramebuffer(point + getEngine().getService<graphics::Viewport>().getVisibleRect().getMin()), .changed = true, .fromPen = fromPen};
    fixture->handleEvent(event);
}

void UiFixture::click(math::Vec2 point) {
    pointer(platform::Event::Type::MouseMove, point);
    frames();
    pointer(platform::Event::Type::MouseDown, point);
    frames();
    pointer(platform::Event::Type::MouseUp, point);
    frames(2);
}

void UiFixture::click(const ui::Gui& gui, std::string_view id) {
    click(getBounds(gui, id).getCenter());
}

void UiFixture::drag(math::Vec2 from, math::Vec2 to, int steps, input::KeyModifiers modifiers) {
    pointer(platform::Event::Type::MouseMove, from, input::MouseButton::Left, modifiers);
    frames();
    pointer(platform::Event::Type::MouseDown, from, input::MouseButton::Left, modifiers);
    frames();

    for (int step = 1; step <= steps; ++step) {
        pointer(platform::Event::Type::MouseMove, from + (to - from) * (static_cast<float>(step) / static_cast<float>(steps)), input::MouseButton::Left, modifiers);
        frames();
    }

    pointer(platform::Event::Type::MouseUp, to, input::MouseButton::Left, modifiers);
    frames(2);
}

void UiFixture::swipe(math::Vec2 from, math::Vec2 to, int steps) {
    touch(platform::Event::Type::TouchBegan, 1, from);
    frames();

    for (int step = 1; step <= steps; ++step) {
        touch(platform::Event::Type::TouchMoved, 1, from + (to - from) * (static_cast<float>(step) / static_cast<float>(steps)));
        frames();
    }

    frames(20);
    touch(platform::Event::Type::TouchEnded, 1, to);
    frames(kSettleFrames);
}

void UiFixture::wheel(math::Vec2 point, float delta, float horizontal, bool precise) {
    pointer(platform::Event::Type::MouseMove, point);
    platform::Event event;
    event.type = platform::Event::Type::MouseScroll;
    event.scroll = {horizontal, delta};
    event.preciseScroll = precise;
    fixture->handleEvent(event);
    frames();
}

void UiFixture::key(input::Key code) {
    for (const platform::Event::Type type : {platform::Event::Type::KeyDown, platform::Event::Type::KeyUp}) {
        platform::Event event;
        event.type = type;
        event.key = code;
        fixture->handleEvent(event);
        frames();
    }
}

void UiFixture::button(input::GamepadButton pressed) {
    input::GamepadState state{.connected = true};
    state.buttons[static_cast<std::size_t>(pressed)] = true;
    fixture->device().setGamepad(0, state);
    frames();
    fixture->device().setGamepad(0, input::GamepadState{.connected = true});
    frames();
}

void UiFixture::stick(math::Vec2 value) {
    input::GamepadState state{.connected = true};
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftX)] = value.x;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftY)] = value.y;
    fixture->device().setGamepad(0, state);
    frames();
}

void UiFixture::type(std::u32string_view text) {
    for (const char32_t character : text) {
        platform::Event event;
        event.type = platform::Event::Type::Character;
        event.character = character;
        fixture->handleEvent(event);
        frames();
    }
}

ui::Component& UiFixture::getComponent(const ui::Gui& gui, std::string_view id) {
    ui::Component* component = gui.find(id);
    if (component == nullptr) {
        throw std::logic_error("The GUI has no component \"" + std::string(id) + "\".");
    }

    return *component;
}

const math::Rect2D& UiFixture::getBounds(const ui::Gui& gui, std::string_view id) const {
    return getComponent(gui, id).getBounds();
}

bool UiFixture::isFocused(const ui::Gui& gui, std::string_view id) {
    const ui::FocusNavigator& focus = getUi().getFocus();
    return focus.getFocusedGui() == &gui && focus.getFocusedName() == id;
}

std::string UiFixture::getFocusedItem() {
    return std::string(getUi().getFocus().getFocusedItem());
}

const RecordedEvent& UiFixture::getLastEvent() const {
    if (events.empty()) {
        throw std::logic_error("No event was reported.");
    }

    return events.back();
}

const RecordedEvent& UiFixture::findLastEvent(std::string_view name) const {
    const auto found = std::ranges::find(events.rbegin(), events.rend(), name, &RecordedEvent::name);
    if (found == events.rend()) {
        throw std::logic_error("No \"" + std::string(name) + "\" event was reported.");
    }

    return *found;
}

std::vector<std::string> UiFixture::getEventNames() const {
    std::vector<std::string> names;
    for (const RecordedEvent& event : events) {
        names.push_back(event.id + ":" + event.name);
    }

    return names;
}

std::size_t UiFixture::countEvents(std::string_view entry) const {
    if (entry.find(':') == std::string_view::npos) {
        throw std::logic_error("The event \"" + std::string(entry) + "\" names no node. Put the id of the node in front, such as \"play:click\".");
    }

    return static_cast<std::size_t>(std::ranges::count(getEventNames(), entry));
}

} // namespace haylen::test
