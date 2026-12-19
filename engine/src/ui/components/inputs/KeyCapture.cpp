#include "ui/components/inputs/KeyCapture.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>

#include <imgui.h>
#include <imgui_internal.h>

#include "haylen/input/ActionMap.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

std::string KeyCapture::describeBinding(std::string_view binding, input::GamepadLabels labels) {
    const std::size_t separator = binding.find(':');
    const std::string_view kind = binding.substr(0, separator);
    std::string name(separator == std::string_view::npos ? std::string_view{} : binding.substr(separator + 1));
    std::string sign;
    if (!name.empty() && (name.back() == '+' || name.back() == '-')) {
        sign = std::string(" ") + name.back();
        name.pop_back();
    }

    // A digit key reads as the number on its key. Otherwise a word starts at each capital letter and at a number after a word, and the name reads in the case of a sentence, so `leftShift` reads Left shift, `keypad0` reads Keypad 0, `f12` stays F12, a word of one letter keeps its capital, such as Left X, and the buttons of the directional pad read D-pad, such as D-pad up.
    if (constexpr std::string_view digit = "digit"; kind == "key" && name.starts_with(digit)) {
        return name.substr(digit.size());
    }

    std::string label;
    for (std::size_t index = 0; index < name.size(); ++index) {
        const auto letter = static_cast<unsigned char>(name[index]);
        const bool number = index > 1 && std::isdigit(letter) != 0 && std::isalpha(static_cast<unsigned char>(name[index - 1])) != 0;
        if (index > 0 && (std::isupper(letter) != 0 || number)) {
            label += ' ';
        }

        label += static_cast<char>(index == 0 ? std::toupper(letter) : letter);
    }

    if (kind == "mouse") {
        return toInnerWords("Mouse " + label);
    }

    if (constexpr std::string_view dpad = "Dpad "; kind == "button" && label.starts_with(dpad)) {
        return toInnerWords("D-pad " + label.substr(dpad.size()));
    }

    if (kind == "button") {
        return toInnerWords("Button " + getFaceLabel(name, labels).value_or(label));
    }

    if (kind == "stick") {
        return toInnerWords(label + " stick");
    }

    return toInnerWords(label + sign);
}

// Lowers the capital that starts each word after the first, except a word of one letter, such as the X of Left X, which names an axis or a key.
std::string KeyCapture::toInnerWords(std::string label) {
    for (std::size_t index = 1; index + 1 < label.size(); ++index) {
        const bool wordStart = label[index - 1] == ' ';
        const bool longWord = std::isalpha(static_cast<unsigned char>(label[index + 1])) != 0;
        if (wordStart && longWord) {
            label[index] = static_cast<char>(std::tolower(static_cast<unsigned char>(label[index])));
        }
    }

    return label;
}

// A face button reads as the letter or the shape the gamepad prints on it, and by its place while the labels are unknown.
std::optional<std::string> KeyCapture::getFaceLabel(std::string_view place, input::GamepadLabels labels) {
    const auto index = static_cast<std::size_t>(std::ranges::find(kFacePlaces, place) - kFacePlaces.begin());
    if (index == kFacePlaces.size()) {
        return std::nullopt;
    }

    switch (labels) {
    case input::GamepadLabels::Letters:
        return std::string(kLetters[index]);
    case input::GamepadLabels::SwappedLetters:
        return std::string(kSwappedLetters[index]);
    case input::GamepadLabels::Shapes:
        return std::string(kShapes[index]);
    case input::GamepadLabels::Unknown:
        return std::nullopt;
    }

    return std::nullopt;
}

// The labels of the first connected gamepad, which prompts and the controls of a settings screen show.
input::GamepadLabels KeyCapture::getLabels(const input::Input& devices) {
    for (std::size_t index = 0; index < input::Input::kMaxGamepads; ++index) {
        if (const input::GamepadState& gamepad = devices.getGamepad(index); gamepad.connected) {
            return gamepad.labels;
        }
    }

    return input::GamepadLabels::Unknown;
}

void KeyCapture::describe(KindBuilder<KeyCapture>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("KeyCapture").parts({"surface", "label"}).event<Changed>().event<Cancelled>();
    builder.property<&KeyCapture::value>("value", {.invalidation = measured, .flags = {.inspect = true}, .player = true});
    builder.property<&KeyCapture::placeholder>("placeholder", {.invalidation = measured});
    builder.property<&KeyCapture::prompt>("prompt", {.invalidation = measured});
    builder.custom<&KeyCapture::readSources, &KeyCapture::writeSources>("sources", {.invalidation = measured});
    builder.custom<&KeyCapture::readCancelWith, &KeyCapture::writeCancelWith>("cancelWith", {.invalidation = Invalidation::kNone});
}

void KeyCapture::readSources(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* listed = reader.take(name, what);
    if (listed == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*listed) || !std::ranges::all_of(*listed, [](const core::Json& entry) { return entry.is_string() && std::ranges::find(kSourceNames, entry.get<std::string>()) != kSourceNames.end(); })) {
        reader.fail(name, "must list \"key\", \"mouse\", \"button\" or \"axis\"");
    }

    sources.clear();
    for (const core::Json& entry : *listed) {
        sources.push_back(entry.get<std::string>());
    }
}

core::Json KeyCapture::writeSources(std::string_view) const {
    return core::Json(sources);
}

void KeyCapture::readCancelWith(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* listed = reader.take(name, what);
    if (listed == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*listed)) {
        reader.fail(name, "must be a list of bindings");
    }

    std::vector<std::string> bindings;
    for (const core::Json& entry : *listed) {
        if (!entry.is_string() || !input::ActionMap::Binding::parse(entry.get<std::string>())) {
            reader.fail(name, "must be a list of bindings such as \"key:escape\"");
        }

        bindings.push_back(entry.get<std::string>());
    }

    cancelWith = std::move(bindings);
}

core::Json KeyCapture::writeCancelWith(std::string_view) const {
    return core::Json(cancelWith);
}

void KeyCapture::completeProperties(const PropertyReader& reader) {
    if (!value.empty() && !input::ActionMap::Binding::parse(value)) {
        reader.fail("value", "must be a binding such as \"key:space\"");
    }
}

math::Vec2 KeyCapture::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float height = context.getMetric(Theme::Metric::ControlHeight);
    const math::Insets padding = Surfaces::getPadding(context, Theme::Surface::Field);
    reportBaseline(padding.top + Widgets::getAlignedBaseline(context, Theme::Font::Body, height - padding.getVertical()));
    return {std::min(constraints.getAvailableWidth(), 320.0F), height};
}

void KeyCapture::render(Context& context, const math::Rect&) {
    const bool wasCapturing = capturing;
    const float radius = context.getMetric(Theme::Metric::ControlRadius);
    const Widgets::Interaction state = Widgets::interact(context, getBounds(), radius, "##capture");
    const ImGuiID itemId = state.id;

    if (takeFocusRequest()) {
        Widgets::focusItem(context, state.id, state.bounds);
    }

    if (state.clicked && !capturing) {
        start(context.getInput(), context.getFrame());
    }

    // While it listens, the field holds every key, button and the pointer, so nothing else in the UI reacts to the input it takes.
    if (capturing) {
        ImGui::SetActiveID(itemId, ImGui::GetCurrentWindow());
        ImGui::SetActiveIdUsingAllKeyboardKeys();

        for (const ImGuiKey held : {ImGuiKey_GamepadFaceDown, ImGuiKey_GamepadFaceRight, ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadDpadDown, ImGuiKey_MouseLeft}) {
            ImGui::SetKeyOwner(held, itemId);
        }

        if (context.getFrame() > startedFrame) {
            if (const std::optional<std::string> binding = listen(context.getInput())) {
                finish(context, *binding);
            }
        }
    }

    // The field takes a value only as it stops listening, and the text of a binding changes with the labels of the gamepad.
    const bool described = !value.empty() && refreshBindingText(context.getInput());
    if (described || capturing != wasCapturing) {
        invalidatePaint();
    }
}

// The binding, the placeholder or the prompt paints over the field, whose look follows the pointer and the listening and paints as the highlight.
void KeyCapture::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect inner = paintContext.getContent().inset(Surfaces::getPadding(context, Theme::Surface::Field));
    std::string_view shown = value.empty() ? context.getText(placeholder) : std::string_view(bindingText);
    if (capturing) {
        const std::string_view asked = context.getText(prompt);
        shown = asked.empty() ? kEllipsis : asked;
    }

    const bool muted = capturing || value.empty();
    Typography::drawAligned(painter, context, Theme::Font::Body, inner, context.getColor(muted ? Theme::Color::TextMuted : Theme::Color::Text), shown, Alignment::Center);
}

void KeyCapture::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const bool hovering = getInteraction().has(InteractionState::State::Hovered);
    const math::Color fill = context.getColor(hovering && !capturing ? Theme::Color::BorderStrong : Theme::Color::Raised);
    Surfaces::draw(painter, context, capturing ? Theme::Surface::FieldFocused : Theme::Surface::Field, paintContext.getBounds(), fill, context.getColor(capturing ? Theme::Color::Focus : Theme::Color::Border));
}

void KeyCapture::drawingStopped(Context&) {
    capturing = false;
    invalidatePaint();
}

bool KeyCapture::accepts(Source source) const {
    return sources.empty() || std::ranges::find(sources, kSourceNames[static_cast<std::size_t>(source)]) != sources.end();
}

void KeyCapture::start(const input::Input& devices, std::uint64_t frame) {
    capturing = true;
    startedFrame = frame;

    for (std::size_t pad = 0; pad < input::Input::kMaxGamepads; ++pad) {
        resting[pad] = devices.getGamepad(pad).axes;
    }
}

// Returns the first binding the devices pressed this frame, with sticks and triggers counting once they travel well away from where they rested when listening started.
std::optional<std::string> KeyCapture::listen(const input::Input& devices) const {
    for (std::size_t code = 0; code < input::Controls::kKeyCount; ++code) {
        const auto pressed = static_cast<input::Key>(code);
        if (devices.isKeyPressed(pressed) && core::EnumNames<input::Key>::name(pressed) != "unknown") {
            return "key:" + std::string(core::EnumNames<input::Key>::name(pressed));
        }
    }

    for (const input::MouseButton button : {input::MouseButton::Left, input::MouseButton::Right, input::MouseButton::Middle}) {
        if (devices.isMousePressed(button)) {
            return "mouse:" + std::string(core::EnumNames<input::MouseButton>::name(button));
        }
    }

    for (std::size_t pad = 0; pad < input::Input::kMaxGamepads; ++pad) {
        for (std::size_t index = 0; index < input::Controls::kGamepadButtonCount; ++index) {
            const auto button = static_cast<input::GamepadButton>(index);
            if (devices.isGamepadPressed(pad, button)) {
                return "button:" + std::string(core::EnumNames<input::GamepadButton>::name(button));
            }
        }

        for (std::size_t index = 0; index < input::Controls::kGamepadAxisCount; ++index) {
            const float travel = devices.getGamepad(pad).axes[index] - resting[pad][index];
            if (std::abs(travel) > kAxisTravel) {
                return "axis:" + std::string(core::EnumNames<input::GamepadAxis>::name(static_cast<input::GamepadAxis>(index))) + (travel > 0.0F ? "+" : "-");
            }
        }
    }

    return std::nullopt;
}

// A binding of `cancelWith` stops listening, a binding of a kind the field does not take is ignored, and any other becomes the value.
void KeyCapture::finish(Context& context, const std::string& binding) {
    if (std::ranges::find(cancelWith, binding) != cancelWith.end()) {
        capturing = false;
        ImGui::ClearActiveID();
        context.emit(*this, Cancelled{});
        return;
    }

    const std::string_view kind = std::string_view(binding).substr(0, binding.find(':'));
    const auto source = static_cast<Source>(std::ranges::find(kSourceNames, kind) - kSourceNames.begin());
    if (!accepts(source)) {
        return;
    }

    capturing = false;
    ImGui::ClearActiveID();
    value = binding;
    context.emit(*this, Changed{.value = value});
}

bool KeyCapture::refreshBindingText(const input::Input& devices) {
    const input::GamepadLabels labels = getLabels(devices);
    if (value == describedValue && labels == describedLabels) {
        return false;
    }

    bindingText = describeBinding(value, labels);
    describedValue = value;
    describedLabels = labels;
    return true;
}

// The binding reads as the field shows it, which its last draw wrote.
bool KeyCapture::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Button;
    element.label.assign(context.getText(capturing ? prompt : placeholder));
    element.value.assign(value.empty() ? std::string_view() : std::string_view(bindingText));
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
