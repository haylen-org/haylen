#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/components/ChoiceItem.hpp"
#include "ui/components/collections/ShownRows.hpp"

namespace haylen::ui {

// Rows of items with an optional picture and caption, of which only the rows in view draw. A draggable list lets the pointer drag its rows to other lists and slot grids and the keyboard, gamepads and remotes choose and carry them.
class List final : public Component {
  public:
    // The row that the person chose and how many quick clicks in one place chose it, 2 for a double click.
    struct Selected {
        static constexpr std::string_view kName = "select";

        std::string item;
        int clicks = 1;

        static void describe(core::TypeBuilder<Selected>& type) {
            type.name("ListSelected").category(core::TypeDescriptor::Category::Event).field<&Selected::item>("item").field<&Selected::clicks>("clicks");
        }
    };

    // The row that the person started to drag or picked up to carry it.
    struct DragStarted {
        static constexpr std::string_view kName = "dragStart";

        std::string item;

        static void describe(core::TypeBuilder<DragStarted>& type) {
            type.name("ListDragStarted").category(core::TypeDescriptor::Category::Event).field<&DragStarted::item>("item");
        }
    };

    // An entry that the person dropped on the list: the row that it landed on, or none for the free room under the rows, which is the end of the list, the id of the list or slot grid that the entry came from and the entry there.
    struct Dropped {
        static constexpr std::string_view kName = "drop";

        std::optional<std::string> item;
        std::string source;
        std::string sourceItem;

        static void describe(core::TypeBuilder<Dropped>& type) {
            type.name("ListDropped").category(core::TypeDescriptor::Category::Event).field<&Dropped::item>("item").field<&Dropped::source>("source").field<&Dropped::sourceItem>("sourceItem");
        }
    };

    List() : Component(makeEntryDefaults(false)) {}

    static void describe(KindBuilder<List>& builder);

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
    void readItems(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeItems(std::string_view name) const;
    [[nodiscard]] std::pair<std::size_t, std::size_t> findRowRange(const Context& context, const math::Rect2D& bounds, float height) const;
    void drawRow(Context& context, const math::Rect2D& bounds, float height, std::size_t index, std::string_view focused);

    // Draws a row above every GUI, where the pointer holds it.
    static void drawLifted(Context& context, const math::Rect2D& area, const ChoiceItem& item);

    // Returns the row that takes the focus in this frame, or nothing when the focus stays where it is.
    [[nodiscard]] std::string_view findFocusedRow(const Context& context);

    // Takes the drops on the free room under the last row, which is the whole of an empty list, as the end of the list.
    void drawEnd(Context& context, const math::Rect2D& bounds, float height);

    std::vector<ChoiceItem> items;

    // Every row is as tall as the others, so one caption makes room for a caption in each of them.
    bool captioned = false;
    std::string selected;
    std::string dragging;

    // The row that a drag or a carry takes away, which stays faint.
    std::string leavingRow;

    // The row that had the focus in the last frame, which draws even outside the view so the focus stays on it.
    std::optional<std::size_t> remembered;
    ShownRows shown;

    // The target of the focus on the free room under the rows in the last frame, or 0 while nothing that the list takes is carried.
    ItemStack::Id end = 0;
};

} // namespace haylen::ui
