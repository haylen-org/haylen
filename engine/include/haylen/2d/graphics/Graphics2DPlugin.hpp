#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/2d/graphics/NodeDrawer2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/ScreenCanvas2D.hpp"
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::text {
class FontFamily;
}

namespace haylen::graphics2d {

class AnimatedBatches2DService;
class Canvases2DService;
class DrawList2D;
class DrawLists2DService;
class Drawables2DService;
class Lighting2DService;
class NodeLights2D;
class Materials2DService;
class Paths2DService;
class PointerComponent2D;
class PolygonShapes2DService;
class SpriteAnimators2DService;
class TileMaps2DService;

// Runs the 2D renderer of the engine, which every 2D module and the UI draw through, provides it as the source-only service `haylen.graphics2d.Renderer2D`, which C++ code and plugins find with `engine.getService<graphics2d::Renderer2D>()`, provides `haylen.graphics2d.Canvases2D`, `haylen.graphics2d.DrawLists2D`, `haylen.graphics2d.Drawables2D`, `haylen.graphics2d.TileMaps2D` and `haylen.graphics2d.AnimatedBatches2D`, through which plugins of every language begin canvases and draw lists of their own, the drawings of the components of their nodes, Tiled maps and crowds, `haylen.lighting2d.Lighting2D`, which tells them the light at a point, and `haylen.animation2d.SpriteAnimators2D`, which shows the frames of their sprite animators in nodes, adds it to the frame composer as a source of the frame, gives the composer the canvas of the screen that the parts of the engine without a dimension draw on, and offers the scene manager every kind of `graphics2d::SceneTransition2D` by its name. It registers the component types `sprite2d`, `text2d`, `frame2d`, `skeleton2d`, `light2d`, `occluder2d` and `pointer2d` of 2D nodes in the nodes plugin and draws trees of 2D nodes through `drawTree`.
class Graphics2DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.graphics2d.Graphics2D";

    // What asks for the light at a point: the light mask and the layer of a draw there, and whether the occluders of the tree shade it.
    struct LightQuery {
        std::uint8_t lightMask = 1;
        int layer = 0;
        bool shadows = true;
    };

    Graphics2DPlugin();
    ~Graphics2DPlugin() override;

    Graphics2DPlugin(const Graphics2DPlugin&) = delete;
    Graphics2DPlugin& operator=(const Graphics2DPlugin&) = delete;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Draws the drawables of a tree of 2D nodes into the open canvas, as `NodeDrawer2D` does.
    NodeDrawer2D::Result drawTree(nodes2d::NodeTree2D& tree);

    // Returns the light map value that the ambient color and the `light2d` components of the nodes of a tree that show leave at a point of the world, in the order of the tree, as `lighting2d::Light2D::illuminate` returns it for the lights that an app draws itself.
    [[nodiscard]] math::Color illuminate(nodes2d::NodeTree2D& tree, math::Color ambient, math::Vec2 point, const LightQuery& query);

    // Shows a texture in a `sprite2d` or `frame2d` component, or shines a `light2d` component through it, which saving names by the package path it loaded from, and throws `std::invalid_argument` for a component of another type.
    void setTexture(const nodes::Component& component, const graphics::Texture& texture) const;

    // Draws a `text2d` component in a family made in code, which saving leaves out, and throws `std::invalid_argument` for a component of another type or no family.
    void setFont(const nodes::Component& component, std::shared_ptr<text::FontFamily> family) const;

    // The type of the `sprite2d` component.
    [[nodiscard]] const std::shared_ptr<const nodes::ComponentType>& getSpriteType() const noexcept {
        return sprites;
    }

    // The sprite of a `sprite2d` component, and showing a sprite in it, such as a frame of an animation, whose texture and placement saving writes. Both throw `std::invalid_argument` for a component of another type.
    [[nodiscard]] const Sprite2D& getSprite(const nodes::Component& component) const;
    void setSprite(const nodes::Component& component, const Sprite2D& sprite) const;

    // The type of the `pointer2d` component, whose components take a `Pointer2D` handle.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getPointerType() const noexcept;

    // Hands the nodes of a tree a pointer that the app aims at a point of the world, such as the cursor of a gamepad, and returns whether a `pointer2d` component took it. The nodes lie over each other by their layers and then in the order of the tree. An event of the kind `Leave` tells that the aim went away.
    bool point(nodes2d::NodeTree2D& tree, const ui::PointerEvent& event, math::Vec2 point) const;

    // Returns the commands of a draw list that a plugin made through `haylen.graphics2d.DrawLists2D`, which the caller keeps and draws in every frame, also after the plugin released the list. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a list that was released or whose owner ended and with `HAYLEN_RESULT_INVALID` for one that left a clip, a fade or a filter open.
    [[nodiscard]] std::shared_ptr<const DrawList2D> getDrawList(HaylenHandle list) const;

  private:
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);
    void offerEffects(core::Engine& engine);

    // Throws `std::invalid_argument` unless the component is valid and of the type.
    static void requireType(const nodes::Component& component, const std::shared_ptr<const nodes::ComponentType>& type);

    Renderer2D renderer;
    std::unique_ptr<PolygonShapes2DService> polygons;
    std::unique_ptr<Paths2DService> paths;
    std::unique_ptr<Materials2DService> materials;
    std::unique_ptr<DrawLists2DService> drawLists;
    std::unique_ptr<Canvases2DService> canvases;
    std::unique_ptr<Drawables2DService> drawables;
    std::unique_ptr<TileMaps2DService> tileMaps;
    std::unique_ptr<AnimatedBatches2DService> animatedBatches;
    std::unique_ptr<ScreenCanvas2D> screenCanvas;
    std::vector<core::Connection> effects;
    NodeDrawer2D drawer;
    std::shared_ptr<const nodes::ComponentType> sprites;
    std::shared_ptr<const nodes::ComponentType> texts;
    std::shared_ptr<const nodes::ComponentType> frames;
    std::shared_ptr<const nodes::ComponentType> skeletons;
    std::shared_ptr<const nodes::ComponentType> lights;
    std::shared_ptr<const nodes::ComponentType> occluders;
    std::shared_ptr<PointerComponent2D> pointers;
    std::unique_ptr<NodeLights2D> nodeLights;
    std::unique_ptr<Lighting2DService> lighting;
    std::unique_ptr<SpriteAnimators2DService> spriteAnimators;
    HaylenObject nodesObject{};
    HaylenObject fontsObject{};
};

} // namespace haylen::graphics2d
