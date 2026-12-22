#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/ComponentChildrenProvider.hpp"

namespace haylen::ui {

class Component;
class LayoutContext;

// The children of a node of a kind of a plugin, which the kind measures and places while the UI measures and arranges the node, through `haylen.ui.ComponentChildren`.
class ContractChildren final : public ComponentChildrenProvider {
  public:
    ContractChildren(std::span<const std::unique_ptr<Component>> nodes, LayoutContext& context, std::vector<bool>& placedChildren) noexcept : children(nodes), layout(context), placed(placedChildren) {}

    [[nodiscard]] std::uint32_t getCount() noexcept override;
    [[nodiscard]] math::Vec2 measure(std::uint32_t index, math::Vec2 available) override;
    void place(std::uint32_t index, math::Rect2D bounds) override;

  private:
    [[nodiscard]] Component& at(std::uint32_t index) const;

    std::span<const std::unique_ptr<Component>> children;
    LayoutContext& layout;
    std::vector<bool>& placed;
};

} // namespace haylen::ui
