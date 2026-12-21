#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/accessibility/AccessibilityProvider.hpp"
#include "haylen/ui/layers/Layer.hpp"

namespace haylen::test {

// A plugin that brings an immediate GUI of its own through the public headers of the engine alone: a layer over the GUIs of the app with a button and a text field, which it hit tests, paints into the list of its turn, edits through the text field of the platform and describes to screen readers in every frame.
class ImmediateGuiPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "test.immediate-gui.ImmediateGui";

    // The places of the button and the field in UI units, and the id of the field among the fields that the platform edits.
    static constexpr math::Rect2D kButton{1400.0F, 100.0F, 300.0F, 100.0F};
    static constexpr math::Rect2D kField{1400.0F, 300.0F, 300.0F, 80.0F};
    static constexpr std::uint64_t kFieldId = 0x494D4D4544494154;

    // The frames that the button glows after a press, which the GUI animates.
    static constexpr int kGlowFrames = 20;

    // What the GUI shows and heard: the presses of its button by the pointer, the accept action of the keys and gamepads and screen readers, the text of its field and whether it edits.
    struct State {
        int clicks = 0;
        int acceptPresses = 0;
        int readerPresses = 0;
        std::string text;
        bool editing = false;
        bool buttonFocused = false;
        int glow = 0;
        int drawnFrames = 0;
    };

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    [[nodiscard]] const State& getState() const noexcept {
        return state;
    }

  private:
    // What screen readers read of the GUI, which reaches the button by the ids it gives its elements.
    class Description final : public ui::AccessibilityProvider {
      public:
        explicit Description(State& guiState) : state(guiState) {}

        void describe(ui::AccessibilityTree& tree, const ui::Context& context) override;
        bool perform(std::uint64_t element, platform::AccessibilityElement::Action action) override;

      private:
        static constexpr std::uint64_t kButtonElement = 1;
        static constexpr std::uint64_t kFieldElement = 2;

        State& state;
    };

    // The layer of the GUI above the GUIs of the app.
    class Gui final : public ui::Layer {
      public:
        Gui(core::Engine& guiEngine, State& guiState);

        [[nodiscard]] int getOrder() const noexcept override {
            return kOrder;
        }
        [[nodiscard]] bool hitTest(math::Vec2 point) const override;
        bool handlePointer(const ui::PointerEvent& event) override;
        bool handleKey(const ui::KeyEvent& event) override;
        bool handleText(const ui::TextEvent& event) override;
        bool handleAction(const ui::ActionEvent& event) override;
        void draw(const DrawContext& context) override;
        [[nodiscard]] bool isAnimating() const override;
        void describeAccessibility(ui::AccessibilityTree& tree, const ui::Context& context) override;

      private:
        static constexpr int kOrder = 10;

        void startEditing();
        void finishEditing();

        core::Engine& engine;
        State& state;
        std::shared_ptr<Description> description;
        graphics::Texture fill;
        std::uint64_t revision = 0;
        bool pressed = false;
    };

    HaylenObject uiObject{};
    State state;
};

} // namespace haylen::test
