#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/RegisteredKind.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "haylen/ui/paint/PaintList.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"
#include "haylen/ui/style/StyleProperty.hpp"
#include "runtime/Owners.hpp"
#include "runtime/PropertySlots.hpp"

struct lua_State;

namespace haylen::lua::ui {

// A node of a component kind that `ui.addComponent` adds, whose properties live in C++ and whose one child the function `build` of the kind makes from them, as the node is built and again once a property changes, and whose function `paint` records drawings into a list that the node plays under its child in the parts of its style whenever its paint changed, which a change of the values of the style properties of the kind does too. The node takes the size of its child.
class ScriptedComponent final : public haylen::ui::Component {
  public:
    // What every node of the kind shares: the names and the defaults of its properties, the Lua state and the function that builds the tree of a node.
    struct Kind final : haylen::ui::RegisteredKind::Shared {
        Kind(std::string kindName, std::vector<PropertySlots::Property> kindProperties, lua_State* state) : name(std::move(kindName)), properties(std::move(kindProperties)), main(state) {}

        // The properties are those of one type, so the nodes keep their values under the functions of the added kind.
        bool takeOver(Shared& added) override;

        std::string name;
        std::vector<PropertySlots::Property> properties;
        lua_State* main = nullptr;
        std::shared_ptr<lua::Owners::Function> build;
        std::shared_ptr<lua::Owners::Function> paint;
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
    void paint(haylen::ui::PaintContext& paintContext, haylen::ui::Painter& painter) override;
    void paintHighlight(haylen::ui::PaintContext& paintContext, haylen::ui::Painter& painter) override;

  private:
    // The keys of the drawings of the list of `paint`: `draw` of every drawing, `bounds` of the drawings that fill a box, and the keys of each kind of drawing.
    static constexpr std::array<std::string_view, 1> kDrawFields{"draw"};
    static constexpr std::array<std::string_view, 1> kBoundsFields{"bounds"};
    static constexpr std::array<std::string_view, 5> kTextFields{"text", "font", "color", "part", "align"};
    static constexpr std::array<std::string_view, 3> kImageFields{"image", "tint", "radius"};
    static constexpr std::array<std::string_view, 4> kLineFields{"points", "width", "color", "closed"};
    static constexpr std::array<std::string_view, 2> kPolygonFields{"points", "color"};
    static constexpr std::array<std::string_view, 1> kBoxFields{"part"};
    static constexpr std::array<std::string_view, 1> kClipFields{"radius"};

    void build(lua_State* L);
    void pushProperties(lua_State* L) const;
    void pushStyle(lua_State* L) const;
    static void pushStyleValues(lua_State* L, std::span<const haylen::ui::StyleProperty> declared, const haylen::ui::ResolvedStyle::Part& part);
    void record(lua_State* L, const haylen::math::Rect2D& content);
    void readDrawing(lua_State* L, int entry);
    [[nodiscard]] haylen::math::Rect2D readBounds(lua_State* L, int entry, std::string_view drawn) const;
    void readTextField(lua_State* L, std::string_view field, haylen::ui::PaintList::Text& text) const;
    static void readImageField(lua_State* L, std::string_view field, haylen::ui::PaintList::Image& image);
    void readLineField(lua_State* L, std::string_view field, haylen::ui::PaintList::Line& line) const;
    void readPolygonField(lua_State* L, std::string_view field, haylen::ui::PaintList::Polygon& polygon) const;
    void readPoints(lua_State* L, std::vector<haylen::math::Vec2>& points) const;
    [[nodiscard]] std::size_t readPart(lua_State* L) const;

    std::shared_ptr<const Kind> kind;
    std::vector<haylen::core::Variant> values;

    // The list of the one tree that the function `build` made last, and the drawings that the function `paint` recorded last.
    haylen::core::Json madeChildren = haylen::core::Json::array();
    haylen::ui::PaintList drawings;
};

} // namespace haylen::lua::ui
