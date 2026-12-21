#pragma once

#include <array>
#include <cstddef>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/components/ChoiceItem.hpp"

namespace haylen::ui {

// Sections under headers that open and close, one child per item in the order of the items. Opening a section closes the others unless several may stay open.
class Accordion final : public Component {
  public:
    // The section that the person opened or closed, where every other section that closes with it reports its own toggle first.
    struct Toggled {
        static constexpr std::string_view kName = "toggle";

        std::string item;
        bool expanded = false;

        static void describe(core::TypeBuilder<Toggled>& type) {
            type.name("AccordionToggled").category(core::TypeDescriptor::Category::Event).field<&Toggled::item>("item").field<&Toggled::expanded>("expanded");
        }
    };

    static void describe(KindBuilder<Accordion>& builder);

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return kUnlimitedChildren;
    }

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;
    void saveKeptState(NodeStateStore::State& state) const override {
        state.expanded = expanded;
    }
    void restoreKeptState(const NodeStateStore::State& state) override;

  private:
    // Where the header of an item lies from the top of the accordion, whether the layout placed its section under it, and the state and the corners of its background.
    struct Row {
        float top = 0.0F;
        bool open = false;
        InteractionState state{};
        std::array<float, 4> radii{};
    };

    void readItems(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeItems(std::string_view name) const;
    void readExpanded(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeExpanded(std::string_view name) const;
    [[nodiscard]] Component* getSection(std::size_t index) const;
    void toggle(Context& context, const ChoiceItem& item);

    std::vector<ChoiceItem> items;
    std::set<std::string, std::less<>> expanded;

    // Whether the app named the open items, which then win over those of the node that this one replaced.
    bool expandedGiven = false;
    bool multiple = false;

    // The rows of the last layout, one for each item, kept so a frame reuses their storage.
    std::vector<Row> rows;
};

} // namespace haylen::ui
