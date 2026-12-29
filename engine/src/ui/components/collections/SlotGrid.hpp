#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/components/collections/ShownRows.hpp"

namespace haylen::ui {

// A grid of square slots that hold pictures and counts, such as an inventory or a hotbar. The pointer drags items between slots and lists of any GUI, and the keyboard, gamepads and remotes carry them with accept. The grid only reports moves, so the app moves its own items.
class SlotGrid final : public Component {
  public:
    // The slot that the person chose and how many quick clicks in one place chose it, 2 for a double click.
    struct Selected {
        static constexpr std::string_view kName = "select";

        std::string item;
        int clicks = 1;

        static void describe(core::TypeBuilder<Selected>& type) {
            type.name("SlotGridSelected").category(core::TypeDescriptor::Category::Event).field<&Selected::item>("item").field<&Selected::clicks>("clicks");
        }
    };

    // The slot that the person started to drag or picked up to carry it.
    struct DragStarted {
        static constexpr std::string_view kName = "dragStart";

        std::string item;

        static void describe(core::TypeBuilder<DragStarted>& type) {
            type.name("SlotGridDragStarted").category(core::TypeDescriptor::Category::Event).field<&DragStarted::item>("item");
        }
    };

    // An entry that the person dropped on a slot: the slot, the id of the slot grid or list that the entry came from and the entry there.
    struct Dropped {
        static constexpr std::string_view kName = "drop";

        std::string item;
        std::string source;
        std::string sourceItem;

        static void describe(core::TypeBuilder<Dropped>& type) {
            type.name("SlotGridDropped").category(core::TypeDescriptor::Category::Event).field<&Dropped::item>("item").field<&Dropped::source>("source").field<&Dropped::sourceItem>("sourceItem");
        }
    };

    SlotGrid() : Component(makeEntryDefaults(true)) {}

    static void describe(KindBuilder<SlotGrid>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

    // A draggable component gives the drag of its items to a press that the mouse or a pen moves past the slop or a finger holds for a long press.
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }
    [[nodiscard]] bool hasDragEntries() const noexcept override {
        return true;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    struct Slot {
        std::string id;
        std::string image{};
        TextValue count{};

        // What screen readers say the slot holds.
        TextValue accessibilityLabel{};
        bool enabled = true;
    };

    void readSlots(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeSlots(std::string_view name) const;
    [[nodiscard]] float getSlotSize(Context& context) const;
    [[nodiscard]] float getGap(Context& context) const;
    [[nodiscard]] math::Rect2D getSlotArea(Context& context, const math::Rect2D& bounds, std::size_t index) const;
    void drawSlot(Context& context, std::size_t index, const math::Rect2D& area, bool focusTarget);
    // While the accessibility tree is enabled, every slot reads as an element of the grid, its label and its count separated by a comma, with whether it is selected.
    void addPart(Context& context, ItemStack::Id item, const Slot& slot, const math::Rect2D& area) const;

    // The share of the height of a slot that its count grows to with the text scale, unless the count takes more at the size that the theme gives it.
    static constexpr float kCountShare = 0.4F;

    // Paints what a slot holds, its picture and its count, and draws a slot above every GUI, where the pointer holds it.
    static void paintItem(Painter& painter, Context& context, const Slot& slot, const math::Rect2D& area);
    static void drawLifted(Context& context, const Slot& slot, const math::Rect2D& area);

    static void paintCount(Painter& painter, Context& context, std::string_view count, const math::Rect2D& area);

    std::vector<Slot> slots;
    std::string selected;
    int columns = 4;
    std::optional<float> slotSize;
    std::optional<float> gap;
    std::string dragging;

    // The slot whose item a drag or a carry takes away, which stays faint.
    std::string leavingSlot;
    ShownRows shown;
};

} // namespace haylen::ui
