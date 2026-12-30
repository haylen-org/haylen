#include "haylen/2d/graphics/Graphics2DPlugin.hpp"

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "2d/graphics/AnimatedBatches2DService.hpp"
#include "2d/graphics/Canvases2DService.hpp"
#include "2d/graphics/DrawLists2DService.hpp"
#include "2d/graphics/Drawables2DService.hpp"
#include "2d/graphics/DrawingPool2D.hpp"
#include "2d/graphics/Lighting2DService.hpp"
#include "2d/graphics/Materials2DService.hpp"
#include "2d/graphics/NodeLights2D.hpp"
#include "2d/graphics/Paths2DService.hpp"
#include "2d/graphics/PolygonShapes2DService.hpp"
#include "2d/graphics/SpriteAnimators2DService.hpp"
#include "2d/graphics/TileMaps2DService.hpp"
#include "FrameComponent2D.hpp"
#include "LightComponent2D.hpp"
#include "OccluderComponent2D.hpp"
#include "PointerComponent2D.hpp"
#include "SkeletonComponent2D.hpp"
#include "SpriteComponent2D.hpp"
#include "TextComponent2D.hpp"
#include "haylen/2d/animation/SpriteAnimators2DClient.hpp"
#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/2d/graphics/SceneTransition2D.hpp"
#include "haylen/core/BuiltInName.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/input/GestureRecognizer.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/ScreenPointers.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"

namespace haylen::graphics2d {

Graphics2DPlugin::Graphics2DPlugin() : polygons(std::make_unique<PolygonShapes2DService>()), paths(std::make_unique<Paths2DService>(*polygons)), materials(std::make_unique<Materials2DService>()), drawLists(std::make_unique<DrawLists2DService>(*polygons, *paths, *materials)), canvases(std::make_unique<Canvases2DService>(renderer, *drawLists)), drawables(std::make_unique<Drawables2DService>(*drawLists)), tileMaps(std::make_unique<TileMaps2DService>(renderer)), animatedBatches(std::make_unique<AnimatedBatches2DService>(renderer, *materials)), nodeLights(std::make_unique<NodeLights2D>()), lighting(std::make_unique<Lighting2DService>(*this)), spriteAnimators(std::make_unique<SpriteAnimators2DService>(*this)) {}

Graphics2DPlugin::~Graphics2DPlugin() = default;

void Graphics2DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.graphics2d");
    definition.setName("2D graphics");
    definition.provide(*this);
    definition.provide(renderer);
    definition.provide(AnimatedBatches2DClient::kName, animatedBatches->getObject());
    definition.provide(Canvases2DClient::kName, canvases->getObject());
    definition.provide(DrawLists2DClient::kName, drawLists->getObject());
    definition.provide(Drawables2DClient::kName, drawables->getObject());
    definition.provide(Materials2DClient::kName, materials->getObject());
    definition.provide(Paths2DClient::kName, paths->getObject());
    definition.provide(PolygonShapes2DClient::kName, polygons->getObject());
    definition.provide(TileMaps2DClient::kName, tileMaps->getObject());
    definition.provide(lighting2d::Lighting2DClient::kName, lighting->getObject());
    definition.provide(animation2d::SpriteAnimators2DClient::kName, spriteAnimators->getObject());
    definition.require(nodes::NodesPlugin::kService, nodesObject, core::PluginDefinition::Need::Optional);
    definition.require(text::FontLibrary::kService, fontsObject, core::PluginDefinition::Need::Optional);
    definition.hook<&Graphics2DPlugin::beginFrame>(core::Stages::kPreUpdate);
}

void Graphics2DPlugin::start(core::Engine& engine) {
    graphics::FrameComposer& composer = engine.getFrameComposer();
    renderer.start(engine.getGraphics(), engine.getJobs(), composer);
    polygons->start(engine);
    paths->start(engine);
    materials->start(engine);
    drawLists->start(engine);
    canvases->start(engine);
    tileMaps->start(engine);
    animatedBatches->start(engine);
    lighting->start(engine);
    spriteAnimators->start(engine);
    engine.getTypes().add<PolygonShape2D>();
    engine.getTypes().add<AnimatedBatch2D>();
    screenCanvas = std::make_unique<ScreenCanvas2D>(renderer);
    composer.addSource(renderer);
    composer.setScreenCanvas(screenCanvas.get());

    offerEffects(engine);
    engine.getEvents().on<core::Engine::AppLowMemory>([this](const core::Engine::AppLowMemory&, core::EventBus::Event&) { renderer.releaseUnshown(); }, {.priority = core::EventBus::kAfterApp, .owner = getLifetime()});

    // An app that leaves out the nodes has no trees, so the types join no registry of component types, and an app without the fonts has no component of text.
    sprites = std::make_shared<SpriteComponent2D>(engine.getTypes(), engine.getAssets(), engine.getGraphics());
    if (engine.findService<text::FontLibrary>() != nullptr) {
        texts = std::make_shared<TextComponent2D>(engine.getTypes(), engine);
    }

    frames = std::make_shared<FrameComponent2D>(engine.getTypes(), engine.getAssets(), engine.getGraphics());
    skeletons = std::make_shared<SkeletonComponent2D>(engine.getTypes());
    lights = std::make_shared<LightComponent2D>(engine.getTypes(), engine.getAssets());
    occluders = std::make_shared<OccluderComponent2D>(engine.getTypes());
    pointers = std::make_shared<PointerComponent2D>(engine.getTypes());
    if (nodes::NodesPlugin* plugin = engine.findService<nodes::NodesPlugin>()) {
        nodes::ComponentTypes& types = plugin->getComponentTypes();
        types.add(sprites);
        if (texts) {
            types.add(texts);
        }

        types.add(frames);
        types.add(skeletons);
        types.add(lights);
        types.add(occluders);
        types.add(pointers);

        // The components of plugins in the group of what 2D nodes show draw the lists that their plugins give them.
        types.setPoolMaker(std::string(DrawablePool2D::kGroup), nodes::Dimension::TwoD, [drawings = drawables->getDrawings()](std::unique_ptr<nodes::ComponentPool> values) { return std::make_unique<DrawingPool2D>(std::move(values), drawings); });
    }
}

// The scenes start after the plugins that offer them effects, so the set names no requirement, and an app without scenes plays no transition.
void Graphics2DPlugin::offerEffects(core::Engine& engine) {
    core::SceneManager* scenes = engine.findService<core::SceneManager>();
    if (scenes == nullptr) {
        return;
    }

    for (const auto& named : core::EnumNames<SceneTransition2D::Kind>::kNames) {
        // clang-format off
        effects.push_back(scenes->addEffect(core::BuiltInName::write(named.first), [kind = named.second](const core::TransitionEffect::Options& options) {
            return std::make_shared<SceneTransition2D>(kind, options);
        }));
        // clang-format on
    }
}

void Graphics2DPlugin::stop(core::Engine& engine) {
    for (core::Connection& effect : effects) {
        effect.disconnect();
    }

    effects.clear();

    graphics::FrameComposer& composer = engine.getFrameComposer();
    composer.setScreenCanvas(nullptr);
    if (renderer.isRunning()) {
        composer.removeSource(renderer);
    }

    if (pointers) {
        pointers->stop();
    }

    screenCanvas.reset();
    spriteAnimators->stop();
    animatedBatches->stop();
    tileMaps->stop();
    drawLists->stop();
    materials->stop();
    paths->stop();
    polygons->stop();
    renderer.stop();
}

// The pointers of the screen come from a plugin that starts after the UI, and so after this one.
void Graphics2DPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    const input::GestureRecognizer* gestures = engine.findService<input::GestureRecognizer>();
    pointers->beginFrame(engine.findService<nodes::ScreenPointers>(), engine.getClock().getUnscaledDelta(), input::GestureRecognizer::getActing(gestures, engine.getAccessibility().getSettings().getPressTimes()), ui::GestureArena::chooseSlop(engine.getSystem().getInfo().touchSlop), engine.getWindow().getPixelDensity());
}

NodeDrawer2D::Result Graphics2DPlugin::drawTree(nodes2d::NodeTree2D& tree) {
    return drawer.draw(renderer, tree);
}

math::Color Graphics2DPlugin::illuminate(nodes2d::NodeTree2D& tree, math::Color ambient, math::Vec2 point, const LightQuery& query) {
    return nodeLights->illuminate(tree, ambient, point, query);
}

std::shared_ptr<const nodes::ComponentType> Graphics2DPlugin::getPointerType() const noexcept {
    return pointers;
}

bool Graphics2DPlugin::point(nodes2d::NodeTree2D& tree, const ui::PointerEvent& event, math::Vec2 point) const {
    return pointers->point(tree, event, point);
}

void Graphics2DPlugin::setTexture(const nodes::Component& component, const graphics::Texture& texture) const {
    if (component.getType() == sprites) {
        Sprite2D sprite = SpriteComponent2D::getSprite(component);
        sprite.texture = texture;
        SpriteComponent2D::setSprite(component, sprite);
        return;
    }

    if (component.getType() == lights) {
        LightComponent2D::setTexture(component, texture);
        return;
    }

    requireType(component, frames);
    FrameComponent2D::setTexture(component, texture);
}

void Graphics2DPlugin::setFont(const nodes::Component& component, std::shared_ptr<text::FontFamily> family) const {
    if (!texts || component.getType() != texts) {
        throw std::invalid_argument("This call needs a component of the type \"text2d\".");
    }

    TextComponent2D::setFont(component, std::move(family));
}

const Sprite2D& Graphics2DPlugin::getSprite(const nodes::Component& component) const {
    requireType(component, sprites);
    return SpriteComponent2D::getSprite(component);
}

void Graphics2DPlugin::setSprite(const nodes::Component& component, const Sprite2D& sprite) const {
    requireType(component, sprites);
    SpriteComponent2D::setSprite(component, sprite);
}

std::shared_ptr<const DrawList2D> Graphics2DPlugin::getDrawList(HaylenHandle list) const {
    std::shared_ptr<const DrawLists2DService::List> shared = drawLists->share(list);
    const DrawList2D& draws = DrawLists2DService::getClosed(*shared);
    return {std::move(shared), &draws};
}

void Graphics2DPlugin::requireType(const nodes::Component& component, const std::shared_ptr<const nodes::ComponentType>& type) {
    if (component.getType() != type) {
        throw std::invalid_argument("This call needs a component of the type \"" + std::string(type->getName()) + "\".");
    }
}

} // namespace haylen::graphics2d
