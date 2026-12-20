#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <imgui.h>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/FocusDirection.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/Popup.hpp"
#include "ui/TextEditor.hpp"

namespace haylen::ui {

// A swatch with the color in text that opens a color picker, with a square of saturation and value, a bar of hue and a bar of opacity, which follow the pointer that presses them, and a field of the color in text.
class ColorField final : public Component {
  public:
    // The color that the person picked, written as `#AARRGGBB`.
    struct Changed {
        static constexpr std::string_view kName = "change";

        std::string value;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("ColorFieldChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::value>("value");
        }
    };

    static void describe(KindBuilder<ColorField>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    // The areas of the picker: the square of saturation and value, the bar of hue, for a field with opacity the bar of opacity, and the field of the color in text under them.
    struct Parts {
        math::Rect square;
        math::Rect hue;
        std::optional<math::Rect> opacity;
        math::Rect text;
    };

    // The channels of the color that the picker shows as sliders to screen readers, where saturation and brightness share the square, since no platform has a role for an area of two values. The square takes the focus once for both, along its width for the saturation and up its height for the brightness.
    enum class Channel : std::uint8_t {
        Saturation,
        Brightness,
        Hue,
        Opacity,
    };

    static constexpr std::size_t kChannelCount = 4;
    static constexpr std::array<std::string_view, kChannelCount> kChannelLabels{"Saturation", "Brightness", "Hue", "Opacity"};
    static constexpr std::array<const char*, kChannelCount> kChannelItems{"##saturation", "##brightness", "##hue", "##opacity"};
    static constexpr std::array<const char*, kChannelCount> kChannelTargets{"##square", "##square", "##hue", "##opacity"};

    // The direction that raises each channel as the picker draws it: the saturation grows to the right, the hue down its bar and the brightness and the opacity up theirs.
    static constexpr std::array<FocusDirection, kChannelCount> kChannelIncreases{FocusDirection::Right, FocusDirection::Up, FocusDirection::Down, FocusDirection::Up};

    // A step of the focus or of a screen reader moves the hue by degrees and the other channels by a share of their range.
    static constexpr double kHueStepDegrees = 5.0;
    static constexpr double kShareStep = 0.05;

    // The parts of the picker that a press presses, which hold the pointer from the press until it lifts.
    static constexpr std::uint32_t kSquarePart = 1;
    static constexpr std::uint32_t kHuePart = 2;
    static constexpr std::uint32_t kOpacityPart = 3;

    static constexpr float kPickerWidth = 360.0F;

    // The size of the squares of the checkerboard that shows through the bar of opacity, as a share of the width of the bar.
    static constexpr float kCheckerShare = 0.5F;

    [[nodiscard]] Parts place(Context& context, const math::Rect& box) const;
    [[nodiscard]] float measureSquare(Context& context) const;

    // Moves the color to where a press of a part of the picker holds the pointer, and returns whether the color changed.
    bool pick(const Parts& parts);

    // A step of one channel, up or down its range.
    struct Step {
        Channel channel = Channel::Saturation;
        int sign = 1;
    };

    // Adds the channels and the field of the picker as focus targets and elements of screen readers, and moves the channel that has the focus by a step of the focus, and returns whether the color changed.
    bool describeChannels(Context& context, const Parts& parts);
    [[nodiscard]] std::optional<Step> findStep(FocusDirection direction) const noexcept;
    [[nodiscard]] FocusNavigator::Steps getSteps(Channel channel) const noexcept;
    [[nodiscard]] static bool isAlong(FocusDirection direction, FocusDirection axis) noexcept;
    [[nodiscard]] float getChannel(Channel channel) const noexcept;
    void setChannel(Channel channel, float share) noexcept;
    static void writeChannel(std::string& written, Channel channel, float share);

    // Takes the color of the hue, saturation, value and opacity of the picker, and returns whether the color changed.
    bool commitPicked();

    // Edits the color in text, and returns whether the color changed.
    bool type(Context& context, const math::Rect& field);
    static void writeColor(std::string& written, math::Color color, bool opacity);
    void paintPicker(Context& context, const Parts& parts) const;
    void paintFocusRing(Painter& painter, Context& context, const math::Rect& area, ImGuiID item, float radius) const;
    static void paintMarker(Painter& painter, const math::Rect& bar, float share);

    // The hue, saturation and value that the picker shows, which keep the hue of a gray and the hue and saturation of black while the person picks.
    void followValue();

    math::Color value = math::Color::white();
    bool alpha = true;
    Popup popup;
    math::Color::Hsv picked{};
    std::array<ImGuiID, kChannelCount> channelTargets{};
    math::Color pickedColor = math::Color::white();
    std::string entry;
    ImGuiID entryItem = 0;
    bool entryInvalid = false;
    TextEditor::Look entryLook;
};

} // namespace haylen::ui
