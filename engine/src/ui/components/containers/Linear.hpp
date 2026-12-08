#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"

namespace haylen::ui {

// Lays children out in a line, down a column or across a row, sharing extra space among children that grow within their size bounds and placing the rest by `justify`. A row that wraps breaks its children into lines, which share the height of the row.
class Linear : public Component {
  public:
    explicit Linear(bool isHorizontal) : horizontal(isHorizontal) {}

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return kUnlimitedChildren;
    }

  protected:
    // Describes the properties every line of children shares, which the description of each such kind adds first.
    template <typename Kind> static void describeLinear(KindBuilder<Kind>& builder) {
        const core::TypeDescriptor::Flags inspected{.inspect = true};
        builder.template property<&Linear::gap>("gap", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = kMaxGap, .flags = {.inspect = true}});
        builder.template property<&Linear::padding>("padding", {.invalidation = Invalidation::kLayout});
        builder.template choice<kJustify, &Linear::justify>("justify", {.invalidation = Invalidation::kLayout, .flags = inspected});
        builder.template choice<Component::kAlignments, &Linear::alignItems>("alignItems", {.invalidation = Invalidation::kLayout, .flags = inspected});
    }

    // Describes how a row wraps its children into lines, which only rows take, since a column has no height to wrap at until it is drawn.
    template <typename Kind> static void describeWrapping(KindBuilder<Kind>& builder) {
        builder.template property<&Linear::wrap>("wrap", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
        builder.template property<&Linear::lineGap>("lineGap", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = kMaxGap, .flags = {.inspect = true}});
    }

    virtual void paint(Context&, const math::Rect&) {}
    [[nodiscard]] virtual math::Insets getPadding(Context&) const;
    [[nodiscard]] virtual bool clipsChildren() const noexcept {
        return false;
    }
    [[nodiscard]] float getGap(Context& context) const;
    [[nodiscard]] math::Vec2 measureContent(Context& context, float availableWidth) override;
    void render(Context& context, const math::Rect& bounds) override;

  private:
    static constexpr double kMaxGap = 10000.0;

    enum class Justify : std::uint8_t {
        Start,
        Center,
        End,
        SpaceBetween,
        SpaceAround,
        SpaceEvenly,
    };

    // A child on its way to its place: the length it starts from along the main axis, the length it takes and whether it still grows.
    struct Slot {
        Component* child = nullptr;
        float base = 0.0F;
        float length = 0.0F;
        bool growing = false;
    };

    static constexpr std::array<std::pair<std::string_view, Justify>, 6> kJustify{{
        {"start", Justify::Start},
        {"center", Justify::Center},
        {"end", Justify::End},
        {"spaceBetween", Justify::SpaceBetween},
        {"spaceAround", Justify::SpaceAround},
        {"spaceEvenly", Justify::SpaceEvenly},
    }};
    [[nodiscard]] float getLineGap(Context& context) const;
    [[nodiscard]] Alignment getChildAlignment(const Component& child) const noexcept;
    [[nodiscard]] float measureLength(Context& context, Component& child, float crossLength) const;
    [[nodiscard]] float boundLength(const Component& child, float length) const noexcept;
    [[nodiscard]] math::Vec2 measureWrapped(Context& context, float inner);
    void breakLines(Context& context, float inner);
    [[nodiscard]] float measureLine(Context& context, std::size_t first, std::size_t last) const;
    [[nodiscard]] std::size_t getLineEnd(std::size_t line) const noexcept;
    void renderLines(Context& context, const math::Rect& bounds, const math::Rect& inner);
    void layOut(Context& context, const math::Rect& bounds);
    void grow(std::size_t first, std::size_t last, float available, float gap);
    void place(Context& context, const math::Rect& line, std::size_t first, std::size_t last, float gap);

    bool horizontal;
    bool wrap = false;
    std::optional<float> gap;
    std::optional<float> lineGap;
    math::Insets padding;
    Justify justify = Justify::Start;
    std::optional<Alignment> alignItems;

    // The children of the last layout, where each wrapped line starts and how tall each line is, kept so a frame reuses their storage.
    std::vector<Slot> slots;
    std::vector<std::size_t> lineStarts;
    std::vector<float> lineHeights;
};

} // namespace haylen::ui
