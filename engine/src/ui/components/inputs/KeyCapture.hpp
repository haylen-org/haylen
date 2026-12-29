#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/GamepadLabels.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/EngineTexts.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// A field that shows an action map binding and, once pressed, listens for the next key, mouse button, gamepad button or gamepad axis and takes it as its binding, such as `key:w` or `button:south`, for a controls settings screen.
class KeyCapture final : public Component {
  public:
    // The binding that the person pressed, such as `key:w`.
    struct Changed {
        static constexpr std::string_view kName = "change";

        std::string value;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("KeyCaptureChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::value>("value");
        }
    };

    // The press of a binding of `cancelWith` while the field listens, which stops listening and keeps the binding it had.
    struct Cancelled {
        static constexpr std::string_view kName = "cancel";

        static void describe(core::TypeBuilder<Cancelled>& type) {
            type.name("KeyCaptureCancelled").category(core::TypeDescriptor::Category::Event);
        }
    };

    static void describe(KindBuilder<KeyCapture>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

    // Writes a binding for people in English, in the case of a sentence, such as Left shift for `key:leftShift`, and a face button by the labels of the gamepad, such as Button A for `button:south` on a gamepad with letters.
    [[nodiscard]] static std::string describeBinding(std::string_view binding, platform::GamepadLabels labels);

    [[nodiscard]] bool answersAccept() const noexcept override {
        return true;
    }

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;
    void drawingStopped(Context&) override;

    // While it listens, the field takes every key, text, action and pointer, so nothing else in the UI or the game reacts to the input it waits for.
    bool handleKey(InputContext&, const KeyEvent&) override {
        return capturing;
    }
    bool handleText(InputContext&, const TextEvent&) override {
        return capturing;
    }
    bool handleAction(InputContext&, const ActionEvent&) override {
        return capturing;
    }
    [[nodiscard]] bool holdsInput() const noexcept override {
        return capturing;
    }

  private:
    using Prefix = input::ActionMap::Binding::Prefix;

    // The kinds of bindings that the field listens for, by the prefix of each binding, such as `key` in `key:space`.
    static constexpr std::array<Prefix, 4> kCaptured{Prefix::Key, Prefix::Mouse, Prefix::Button, Prefix::Axis};

    static constexpr std::array<std::string_view, 4> kFacePlaces{"south", "east", "west", "north"};
    static constexpr std::array<std::string_view, 4> kLetters{"A", "B", "X", "Y"};
    static constexpr std::array<std::string_view, 4> kSwappedLetters{"B", "A", "Y", "X"};
    static constexpr std::array<std::string_view, 4> kShapes{"Cross", "Circle", "Square", "Triangle"};
    static constexpr float kAxisTravel = 0.6F;
    static constexpr std::string_view kEllipsis = "\xE2\x80\xA6";

    // Returns the key of the texts of the app that names the control of a binding, such as `haylen.ui.controls.key.leftShift`, where a face button goes by the letter or the shape on it.
    [[nodiscard]] static std::string getTextKey(std::string_view binding, platform::GamepadLabels labels);

    // Takes the sign of an axis from the end of a name, and returns it as a text follows with it, such as ` +`, or nothing for a name without a sign.
    [[nodiscard]] static std::string takeSign(std::string& name);
    [[nodiscard]] static std::string toInnerWords(std::string label);
    [[nodiscard]] static std::optional<std::string> getFaceLabel(std::string_view place, platform::GamepadLabels labels);
    [[nodiscard]] static platform::GamepadLabels getLabels(const input::Input& devices);
    void readSources(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeSources(std::string_view name) const;
    void readCancelWith(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeCancelWith(std::string_view name) const;
    [[nodiscard]] std::optional<std::string> listen(const input::Input& devices) const;
    [[nodiscard]] bool accepts(Prefix prefix) const;
    void start(const input::Input& devices, std::uint64_t frame);
    void finish(Context& context, const std::string& binding);

    // Writes the text of the binding again when the binding, the labels of the gamepad or the texts of the app changed, and returns whether it did.
    [[nodiscard]] bool refreshBindingText(Context& context);

    std::string value;
    TextValue placeholder;
    TextValue prompt;
    std::vector<Prefix> sources;
    std::vector<std::string> cancelWith{"key:escape"};
    std::array<std::array<float, input::Controls::kGamepadAxisCount>, input::Input::kMaxGamepads> resting{};
    std::uint64_t startedFrame = 0;
    bool capturing = false;
    std::string bindingText;
    std::string describedValue;
    std::uint64_t describedTexts = 0;
    platform::GamepadLabels describedLabels = platform::GamepadLabels::Unknown;
};

} // namespace haylen::ui
