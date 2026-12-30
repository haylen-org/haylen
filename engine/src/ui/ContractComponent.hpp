#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/AccessibilityElementsProvider.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/ComponentControlClient.hpp"
#include "haylen/ui/ComponentKindClient.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// A node of a kind that a plugin adds through `haylen.ui.ComponentKinds`, which holds the object that the kind made for it, hands its layout, its paint and the layout of its children to the kind, and its input, its states and what screen readers read of it to the control of the kind.
class ContractComponent final : public Component {
  public:
    // The nodes of the kinds of plugins by the objects that their kinds made.
    using Nodes = std::unordered_map<const void*, ContractComponent*>;

    // What every node of the kind shares.
    struct Kind {
        ComponentKindClient component;
        ComponentControlClient control;
        std::uint32_t childLimit = 0;
        bool focusable = false;
        std::shared_ptr<Nodes> nodes;
    };

    ContractComponent(Kind description, HaylenInstance nodeObject);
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
    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return kind.childLimit;
    }
    [[nodiscard]] PointerCoverage getPointerCoverage() const noexcept override;
    void handlePointer(InputContext& input, const PointerEvent& event) override;
    bool handleKey(InputContext& input, const KeyEvent& event) override;
    bool handleAction(InputContext& input, const ActionEvent& event) override;
    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return kind.focusable;
    }
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& content) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    // Where the control adds the one element of the node, whose id, parent and place the UI keeps.
    class Description final : public AccessibilityElementsProvider {
      public:
        explicit Description(platform::AccessibilityElement& target) noexcept : element(target) {}

        void add(const platform::AccessibilityClient::Element& described) override;

      private:
        platform::AccessibilityElement& element;
        bool added = false;
    };

    void interact(Context& context);
    void addStates();

    Kind kind;
    HaylenInstance object;
    std::vector<bool> placed;
};

} // namespace haylen::ui
