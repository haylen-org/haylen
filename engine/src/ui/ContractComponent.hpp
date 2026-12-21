#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/ComponentKindClient.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// A node of a kind that a plugin adds through `haylen.ui.ComponentKinds`, which holds the object that the kind made for it and hands its layout and its paint to the kind.
class ContractComponent final : public Component {
  public:
    ContractComponent(ComponentKindClient kindClient, HaylenInstance nodeObject) noexcept : kind(kindClient), object(nodeObject) {}
    ~ContractComponent() override;

    ContractComponent(const ContractComponent&) = delete;
    ContractComponent& operator=(const ContractComponent&) = delete;
    ContractComponent(ContractComponent&&) = delete;
    ContractComponent& operator=(ContractComponent&&) = delete;

    [[nodiscard]] void* getTarget() noexcept override {
        return object.pointer;
    }
    [[nodiscard]] const void* getTarget() const noexcept override {
        return object.pointer;
    }

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& content) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    ComponentKindClient kind;
    HaylenInstance object;
};

} // namespace haylen::ui
