#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/EngineTexts.hpp"
#include "haylen/ui/FocusDirection.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/Popup.hpp"
#include "ui/editing/EditableText.hpp"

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

    // The field of the color in text hears the keys and the text while it edits.
    bool handleKey(InputContext& input, const KeyEvent& event) override;
    bool handleText(InputContext& input, const TextEvent& event) override;
    bool handleAction(InputContext& input, const ActionEvent& event) override;

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    // While the picker shows, left and right step the channel that has the focus.
    [[nodiscard]] bool usesFocusDirection(FocusDirection direction) const noexcept override;

    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    // The areas of the picker: the square of saturation and value, the bar of hue, for a field with opacity the bar of opacity, and the field of the color in text under them.
    struct Parts {
        math::Rect2D square;
        math::Rect2D hue;
        std::optional<math::Rect2D> opacity;
        math::Rect2D text;
    };

    // The channels of the color that the picker shows as sliders to the focus and to screen readers, where saturation and brightness share the square, since no platform has a role for an area of two values.
    enum class Channel : std::uint8_t {
        Saturation,
        Brightness,
        Hue,
        Opacity,
    };

    static constexpr std::size_t kChannelCount = 4;
    static constexpr std::array<EngineTexts::Id, kChannelCount> kChannelTexts{EngineTexts::Id::Saturation, EngineTexts::Id::Brightness, EngineTexts::Id::Hue, EngineTexts::Id::Opacity};
    static constexpr std::array<const char*, kChannelCount> kChannelItems{"##saturation", "##brightness", "##hue", "##opacity"};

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

    [[nodiscard]] Parts place(Context& context, const math::Rect2D& box) const;
    [[nodiscard]] float measureSquare(Context& context) const;

    // Moves the color to where a press of a part of the picker holds the pointer, and returns whether the color changed.
    bool pick(const Parts& parts);

    // Adds the channels and the field of the picker as focus targets and elements of screen readers, and moves the channel that has the focus by a step of the focus, and returns whether the color changed.
    bool describeChannels(Context& context, const Parts& parts);
    // Up and down walk the channels and the text field in the order of reading, since the bars lie beside the square, where left and right step the channel.
    void moveFocus(Context& context, const Parts& parts, FocusDirection direction);
    [[nodiscard]] std::optional<Channel> getFocusedChannel(ItemStack::Id focused) const noexcept;
    [[nodiscard]] float getChannel(Channel channel) const noexcept;
    void setChannel(Channel channel, float share) noexcept;
    [[nodiscard]] std::string_view describeChannel(Context& context, Channel channel);

    // Takes the color of the hue, saturation, value and opacity of the picker, and returns whether the color changed.
    bool commitPicked();

    // Edits the color in text, and returns whether the color changed.
    bool type(Context& context, const math::Rect2D& field);
    static void writeColor(std::string& written, math::Color color, bool opacity);
    void paintPicker(Context& context, const Parts& parts) const;
    void paintFocusRing(Painter& painter, Context& context, const math::Rect2D& area, ItemStack::Id item, float radius) const;
    static void paintMarker(Painter& painter, const math::Rect2D& bar, float share);

    // The hue, saturation and value that the picker shows, which keep the hue of a gray and the hue and saturation of black while the person picks.
    void followValue();

    math::Color value = math::Color::white();
    bool alpha = true;
    Popup popup{"##picker"};
    math::Color::Hsv picked{};
    TextValue hueText = EngineTexts::toValue(EngineTexts::Id::Degrees);
    std::optional<int> describedDegrees;
    std::array<ItemStack::Id, kChannelCount> channelItems{};
    math::Color pickedColor = math::Color::white();
    std::string entry;
    ItemStack::Id entryItem = 0;
    bool entryInvalid = false;
    EditableText entryField;
};

} // namespace haylen::ui
