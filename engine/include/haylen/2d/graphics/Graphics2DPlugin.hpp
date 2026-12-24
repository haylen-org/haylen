#pragma once

#include <memory>
#include <vector>

#include "haylen/2d/graphics/NodeDrawer2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/ScreenCanvas2D.hpp"
#include "haylen/2d/graphics/Sprite.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::text {
class Font;
}

namespace haylen::graphics2d {

class Canvases2DService;
class DrawLists2DService;
class PolygonShapes2DService;

// Runs the 2D renderer of the engine, which every 2D module and the UI draw through, provides it as the source-only service `haylen.graphics2d.Renderer2D`, which C++ code and plugins find with `engine.getService<graphics2d::Renderer2D>()`, provides `haylen.graphics2d.Canvases2D` and `haylen.graphics2d.DrawLists2D`, through which plugins of every language begin canvases and draw lists of their own, adds it to the frame composer as a source of the frame, gives the composer the canvas of the screen that the parts of the engine without a dimension draw on, and offers the scene manager every kind of `graphics2d::SceneTransition` by its name. It registers the component types `sprite2d`, `text2d`, `frame2d` and `skeleton2d` of 2D nodes in the nodes plugin and draws trees of 2D nodes through `drawTree`.
class Graphics2DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.graphics2d.Graphics2D";

    Graphics2DPlugin();
    ~Graphics2DPlugin() override;

    Graphics2DPlugin(const Graphics2DPlugin&) = delete;
    Graphics2DPlugin& operator=(const Graphics2DPlugin&) = delete;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Draws the drawables of a tree of 2D nodes into the open canvas, as `NodeDrawer2D` does.
    NodeDrawer2D::Result drawTree(nodes2d::NodeTree2D& tree);

    // Shows a texture in a `sprite2d` or `frame2d` component, which saving names by the package path it loaded from, and throws `std::invalid_argument` for a component of another type.
    void setTexture(const nodes::Component& component, const graphics::Texture& texture) const;

    // Draws a `text2d` component in a font made in code, which saving leaves out, and throws `std::invalid_argument` for a component of another type or no font.
    void setFont(const nodes::Component& component, std::shared_ptr<text::Font> font) const;

    // The sprite of a `sprite2d` component, and showing a sprite in it, such as a frame of an animation, whose texture and placement saving writes. Both throw `std::invalid_argument` for a component of another type.
    [[nodiscard]] const Sprite& getSprite(const nodes::Component& component) const;
    void setSprite(const nodes::Component& component, const Sprite& sprite) const;

  private:
    void offerEffects(core::Engine& engine);

    // Throws `std::invalid_argument` unless the component is valid and of the type.
    static void requireType(const nodes::Component& component, const std::shared_ptr<const nodes::ComponentType>& type);

    Renderer2D renderer;
    std::unique_ptr<PolygonShapes2DService> polygons;
    std::unique_ptr<DrawLists2DService> drawLists;
    std::unique_ptr<Canvases2DService> canvases;
    std::unique_ptr<ScreenCanvas2D> screenCanvas;
    std::vector<core::Connection> effects;
    NodeDrawer2D drawer;
    std::shared_ptr<const nodes::ComponentType> sprites;
    std::shared_ptr<const nodes::ComponentType> texts;
    std::shared_ptr<const nodes::ComponentType> frames;
    std::shared_ptr<const nodes::ComponentType> skeletons;
    HaylenObject nodesObject{};
    HaylenObject fontsObject{};
};

} // namespace haylen::graphics2d
