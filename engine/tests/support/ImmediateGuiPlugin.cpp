#include "support/ImmediateGuiPlugin.hpp"

#include <cstdint>
#include <memory>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Sprite.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/UiPlugin.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/input/ActionEvent.hpp"
#include "haylen/ui/input/KeyEvent.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/input/TextEvent.hpp"

namespace haylen::test {

void ImmediateGuiPlugin::define(core::PluginDefinition& definition) {
    definition.setId("test.immediate-gui");
    definition.setName("Immediate GUI");
    definition.require(ui::UiPlugin::kService, uiObject);
    definition.provide(*this);
}

void ImmediateGuiPlugin::start(core::Engine& engine) {
    engine.getService<ui::UiPlugin>().addLayer(std::make_shared<Gui>(engine, state), getLifetime());
}

// A GUI that ends while its field edits hands the keyboard back.
void ImmediateGuiPlugin::stop(core::Engine& engine) {
    if (state.editing) {
        engine.getWindow().getTextInput().finish();
    }
}

void ImmediateGuiPlugin::Description::describe(ui::AccessibilityTree& tree, const ui::Context& context) {
    using Element = platform::AccessibilityElement;
    const std::uint8_t states = state.buttonFocused ? Element::Focused : 0U;
    tree.addProvided(context, {.id = kButtonElement, .bounds = kButton, .role = Element::Role::Button, .label = "Fire", .states = states, .actions = Element::Activate});
    tree.addProvided(context, {.id = kFieldElement, .bounds = kField, .role = Element::Role::TextField, .label = "Call sign", .value = state.text});
}

bool ImmediateGuiPlugin::Description::perform(std::uint64_t element, platform::AccessibilityElement::Action action) {
    if (element != kButtonElement || action != platform::AccessibilityElement::Activate) {
        return false;
    }

    ++state.readerPresses;
    state.glow = kGlowFrames;
    return true;
}

ImmediateGuiPlugin::Gui::Gui(core::Engine& guiEngine, State& guiState) : engine(guiEngine), state(guiState), description(std::make_shared<Description>(guiState)), fill(guiEngine.getGraphics().createTexture(4, 4, math::Color::white())) {}

bool ImmediateGuiPlugin::Gui::hitTest(math::Vec2 point) const {
    return kButton.contains(point) || kField.contains(point);
}

// A press on the button clicks once it lifts over the button, and a press on the field starts editing it, while a press anywhere else of the GUI ends the editing.
bool ImmediateGuiPlugin::Gui::handlePointer(const ui::PointerEvent& event) {
    using Kind = ui::PointerEvent::Kind;
    if (event.kind == Kind::Down) {
        pressed = kButton.contains(event.position);
        if (kField.contains(event.position)) {
            startEditing();
        } else if (state.editing) {
            finishEditing();
        }

        return hitTest(event.position);
    }

    if (event.kind == Kind::Up && pressed) {
        pressed = false;
        if (kButton.contains(event.position)) {
            ++state.clicks;
            state.glow = kGlowFrames;
            state.buttonFocused = true;
        }

        return true;
    }

    if (event.kind == Kind::Cancel) {
        pressed = false;
    }

    return false;
}

// The keys of the accept action reach the button while it holds the focus, and the GUI keeps them until they go up.
bool ImmediateGuiPlugin::Gui::handleKey(const ui::KeyEvent& event) {
    return state.buttonFocused && (event.key == input::Key::Space || event.key == input::Key::Enter);
}

// The accept action presses the button while it holds the focus, from whatever device the player presses it with.
bool ImmediateGuiPlugin::Gui::handleAction(const ui::ActionEvent& event) {
    if (!state.buttonFocused || event.action != ui::NavigationInput::Action::Accept) {
        return false;
    }

    if (event.down && !event.cancelled) {
        ++state.acceptPresses;
        state.glow = kGlowFrames;
    }

    return true;
}

// The field takes the edits of its own native field and finishes once the person submits it.
bool ImmediateGuiPlugin::Gui::handleText(const ui::TextEvent& event) {
    if (!state.editing || event.edit.field != kFieldId) {
        return false;
    }

    if (event.kind == ui::TextEvent::Kind::Edit) {
        state.text = event.edit.text;
        return true;
    }

    if (event.kind == ui::TextEvent::Kind::Action) {
        finishEditing();
        return true;
    }

    return false;
}

void ImmediateGuiPlugin::Gui::draw(const DrawContext& context) {
    const math::Color button = state.glow > 0 ? math::Color{1.0F, 0.8F, 0.3F, 1.0F} : math::Color{0.3F, 0.4F, 0.9F, 1.0F};
    const math::Color field = state.editing ? math::Color{1.0F, 1.0F, 1.0F, 1.0F} : math::Color{0.8F, 0.8F, 0.8F, 1.0F};
    context.renderer.beginWorld(context.camera);
    context.renderer.draw({.texture = fill, .position = kButton.getMin(), .size = kButton.getSize(), .pivot = {0.0F, 0.0F}, .color = button});
    context.renderer.draw({.texture = fill, .position = kField.getMin(), .size = kField.getSize(), .pivot = {0.0F, 0.0F}, .color = field});

    ++state.drawnFrames;
    if (state.glow > 0) {
        --state.glow;
    }
}

bool ImmediateGuiPlugin::Gui::isAnimating() const {
    return state.glow > 0;
}

void ImmediateGuiPlugin::Gui::describeAccessibility(ui::AccessibilityTree& tree, const ui::Context& context) {
    tree.graft(context, description, 1, kButton.merged(kField), platform::AccessibilityElement::Role::Group, "Immediate GUI");
}

// The field asks the platform for its native text field, in framebuffer pixels, with a revision that grows whenever the GUI itself changes the text.
void ImmediateGuiPlugin::Gui::startEditing() {
    const math::Rect2D design = engine.getService<ui::UiPlugin>().getContext().toDesign(kField);
    const graphics::Viewport& viewport = engine.getService<graphics::Viewport>();
    const math::Rect2D bounds = math::Rect2D::fromMinMax(viewport.toFramebuffer(design.getMin()), viewport.toFramebuffer(design.getMax()));
    ++revision;
    state.editing = true;
    engine.getWindow().getTextInput().edit({.id = kFieldId, .revision = revision, .text = state.text, .bounds = bounds, .caret = bounds});
}

void ImmediateGuiPlugin::Gui::finishEditing() {
    state.editing = false;
    engine.getWindow().getTextInput().finish();
}

} // namespace haylen::test
