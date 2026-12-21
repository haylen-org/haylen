#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "runtime/Owners.hpp"
#include "runtime/PropertySlots.hpp"

struct lua_State;

namespace haylen::lua::ui {

// A node of a component kind that `ui.addComponent` adds, whose properties live in C++ and whose one child the function `build` of the kind makes from them, as the node is built and again once a property changes. The node takes the size of its child.
class ScriptedComponent final : public haylen::ui::Component {
  public:
    // What every node of the kind shares: the names and the defaults of its properties, the Lua state and the function that builds the tree of a node.
    struct Kind {
        std::string name;
        std::vector<PropertySlots::Property> properties;
        lua_State* main = nullptr;
        std::shared_ptr<lua::Owners::Function> build;
    };

    explicit ScriptedComponent(std::shared_ptr<const Kind> value);

    [[nodiscard]] void* getTarget() noexcept override {
        return values.data();
    }
    [[nodiscard]] const void* getTarget() const noexcept override {
        return values.data();
    }
    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return 1;
    }
    [[nodiscard]] bool isComposite() const noexcept override {
        return true;
    }
    [[nodiscard]] haylen::core::Json makeChildren() override;

  protected:
    [[nodiscard]] haylen::math::Vec2 measureContent(haylen::ui::LayoutContext& layout, const haylen::ui::Constraints& constraints) override;
    void arrangeContent(haylen::ui::LayoutContext& layout, const haylen::math::Rect2D& bounds) override;
    void render(haylen::ui::Context& context, const haylen::math::Rect2D& bounds) override;

  private:
    void build(lua_State* L);

    std::shared_ptr<const Kind> kind;
    std::vector<haylen::core::Variant> values;

    // The list of the one tree that the function `build` made last.
    haylen::core::Json madeChildren = haylen::core::Json::array();
};

} // namespace haylen::lua::ui
