#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "haylen/ui/layout/DirectionalInsets.hpp"

namespace haylen::ui {

// Lays children out in a line, down a column or across a row, sharing extra space among children that grow within their size bounds and placing the rest by `justify`. A row or a column that wraps breaks its children into lines, a row into lines below each other and a column into lines beside each other, which `alignLines` places across the container, and the children of a row that align by their baselines line up the first lines of their text.
class Linear : public Component {
  public:
    enum class Justify : std::uint8_t {
        Start,
        Center,
        End,
        SpaceBetween,
        SpaceAround,
        SpaceEvenly,
    };

    enum class LineAlignment : std::uint8_t {
        Start,
        Center,
        End,
        SpaceBetween,
        SpaceAround,
        Stretch,
    };

    explicit Linear(bool isHorizontal) : horizontal(isHorizontal) {}

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return kUnlimitedChildren;
    }

    [[nodiscard]] math::Insets getContentPadding(Context& context) const final;

  protected:
    // Describes the properties every line of children shares, which the description of each such kind adds first.
    template <typename Kind> static void describeLinear(KindBuilder<Kind>& builder) {
        const core::TypeDescriptor::Flags inspected{.inspect = true};
        builder.template property<&Linear::gap>("gap", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = kMaxGap, .flags = {.inspect = true}});
        builder.template property<&Linear::padding>("padding", {.invalidation = Invalidation::kLayout});
        builder.template choice<&Linear::justify>("justify", {.invalidation = Invalidation::kLayout, .flags = inspected});
        builder.template choice<&Linear::alignItems>("alignItems", {.invalidation = Invalidation::kLayout, .flags = inspected});
    }

    // Describes how a row or a column wraps its children into lines, which the rows and columns of apps take, while the containers built on a line, such as a form or a window, keep one line.
    template <typename Kind> static void describeWrapping(KindBuilder<Kind>& builder) {
        const core::TypeDescriptor::Flags inspected{.inspect = true};
        builder.template property<&Linear::wrap>("wrap", {.invalidation = Invalidation::kLayout, .flags = inspected});
        builder.template property<&Linear::lineGap>("lineGap", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = kMaxGap, .flags = inspected});
        builder.template property<&Linear::maxItemsPerLine>("maxItemsPerLine", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = kMaxItemsPerLine, .flags = inspected});
        builder.template choice<&Linear::alignLines>("alignLines", {.invalidation = Invalidation::kLayout, .flags = inspected});
    }

    [[nodiscard]] virtual math::Insets getPadding(Context&) const;
    [[nodiscard]] virtual bool clipsChildren() const noexcept {
        return false;
    }
    [[nodiscard]] float getGap(Context& context) const;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    // Draws the children inside the clip of the container, which a window that keeps its title bar apart gives as its body.
    void drawClipped(Context& context, const math::Rect2D& clip);

  private:
    static constexpr double kMaxGap = 10000.0;
    static constexpr double kMaxItemsPerLine = 10000.0;

    // How far a measured width may pass the width it was measured at and still count as fitting, which covers the rounding of the sums of a layout.
    static constexpr float kFitSlack = 0.01F;

    // A child on its way to its place: the length it starts from along the main axis, the length it takes and whether it still grows.
    struct Slot {
        Component* child = nullptr;
        float base = 0.0F;
        float length = 0.0F;
        bool growing = false;
    };

    [[nodiscard]] float getLineGap(Context& context) const;
    [[nodiscard]] Alignment getChildAlignment(const Component& child) const noexcept;
    [[nodiscard]] bool isBaselineAligned(const Component& child) const noexcept;
    [[nodiscard]] float measureLength(LayoutContext& layout, Component& child, float width) const;
    [[nodiscard]] float boundLength(const Component& child, float length) const noexcept;
    [[nodiscard]] math::Vec2 measureGrown(LayoutContext& layout, Component& child, float width) const;
    [[nodiscard]] math::Vec2 measureWrapped(LayoutContext& layout, float width, float height);
    void breakLines(LayoutContext& layout, float available, float width);
    [[nodiscard]] bool hasRoom(std::size_t taken) const noexcept;
    [[nodiscard]] bool showsContent(LayoutContext& layout, std::size_t first, std::size_t last, float available, float gap);
    [[nodiscard]] bool fitsContent(LayoutContext& layout, Component& child, float width) const;
    [[nodiscard]] float measureTaken(LayoutContext& layout, const Slot& slot, float width) const;

    // The length a line takes across the container: the height of a line of a row, or the width of a line of a column, whose children measure at the width the column offers.
    [[nodiscard]] float measureLine(LayoutContext& layout, std::size_t first, std::size_t last, float width) const;

    // The longest distance from the top of a child that aligns by its baseline to its baseline in a line, where a child without text counts its bottom as its baseline.
    [[nodiscard]] std::optional<float> measureAscent(LayoutContext& layout, std::size_t first, std::size_t last) const;
    [[nodiscard]] std::size_t getLineEnd(std::size_t line) const noexcept;
    void arrangeLines(LayoutContext& layout, const math::Rect2D& inner);
    void grow(std::size_t first, std::size_t last, float available, float gap);
    void place(LayoutContext& layout, const math::Rect2D& line, std::size_t first, std::size_t last, float gap);

    bool horizontal;
    bool wrap = false;
    std::optional<float> gap;
    std::optional<float> lineGap;

    // The most children that one line takes, where 0 lets a line take every child that fits.
    int maxItemsPerLine = 0;
    LineAlignment alignLines = LineAlignment::Stretch;
    DirectionalInsets padding;
    Justify justify = Justify::Start;
    std::optional<Alignment> alignItems;

    // The children of the last layout, where each wrapped line starts and how much room each line takes across the container, kept so a frame reuses their storage.
    std::vector<Slot> slots;
    std::vector<std::size_t> lineStarts;
    std::vector<float> lineBreadths;

    // Whether the lines of a wrapping row or column took more room than the container when it was last arranged, so it cuts them at its edges as it draws.
    bool overflowing = false;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Linear::Justify> : EnumTable<haylen::ui::Linear::Justify> {
    static constexpr std::array<Entry, 6> kNames{{
        {"start", Value::Start},
        {"center", Value::Center},
        {"end", Value::End},
        {"spaceBetween", Value::SpaceBetween},
        {"spaceAround", Value::SpaceAround},
        {"spaceEvenly", Value::SpaceEvenly},
    }};
};

template <> struct EnumNames<haylen::ui::Linear::LineAlignment> : EnumTable<haylen::ui::Linear::LineAlignment> {
    static constexpr std::array<Entry, 6> kNames{{
        {"start", Value::Start},
        {"center", Value::Center},
        {"end", Value::End},
        {"spaceBetween", Value::SpaceBetween},
        {"spaceAround", Value::SpaceAround},
        {"stretch", Value::Stretch},
    }};
};

} // namespace haylen::core
