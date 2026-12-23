#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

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

// Places children in cells of equal width, a number of columns or as many as fit at a minimum width, with each row as tall as its tallest child.
class Grid final : public Component {
  public:
    static void describe(KindBuilder<Grid>& builder);

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return kUnlimitedChildren;
    }

    [[nodiscard]] math::Insets getContentPadding(Context& context) const override;

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;

  private:
    static constexpr int kMaxColumns = 64;
    static constexpr double kMaxLength = 10000.0;

    void readColumns(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeColumns(std::string_view name) const;
    [[nodiscard]] float getGap(Context& context) const;
    [[nodiscard]] float getRowGap(Context& context) const;
    [[nodiscard]] std::size_t countColumns(Context& context, float width) const;
    [[nodiscard]] Alignment getChildAlignment(const Component& child) const noexcept;

    // Measures the rows at a width into `rows` and returns the width of a cell.
    float measureRows(LayoutContext& layout, float width);

    int columns = 2;
    bool columnsSet = false;
    float minColumnWidth = 0.0F;
    std::optional<float> gap;
    std::optional<float> rowGap;
    DirectionalInsets padding;
    std::optional<Alignment> alignItems;

    // The heights of the rows of the last measure, kept so a layout reuses their storage.
    std::vector<float> rows;
    float widest = 0.0F;
};

} // namespace haylen::ui
