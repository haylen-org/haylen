#include "haylen/3d/graphics/Graphics3DPlugin.hpp"

#include <algorithm>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include "3d/gltf/LimitOptions3D.hpp"
#include "3d/graphics/Antialiasings3DService.hpp"
#include "3d/graphics/BehaviorComponent3D.hpp"
#include "3d/graphics/BehaviorOperations3DService.hpp"
#include "3d/graphics/BillboardKit3D.hpp"
#include "3d/graphics/CameraComponent3D.hpp"
#include "3d/graphics/Cameras3DService.hpp"
#include "3d/graphics/ClipGroupComponent3D.hpp"
#include "3d/graphics/DecalComponent3D.hpp"
#include "3d/graphics/EnvironmentComponent3D.hpp"
#include "3d/graphics/FogVolumeComponent3D.hpp"
#include "3d/graphics/GuiPanelComponent3D.hpp"
#include "3d/graphics/GuiPanels3D.hpp"
#include "3d/graphics/GuiPanels3DService.hpp"
#include "3d/graphics/LightComponent3D.hpp"
#include "3d/graphics/LightProbeGridComponent3D.hpp"
#include "3d/graphics/LightProbes3DService.hpp"
#include "3d/graphics/LightProfiles3DService.hpp"
#include "3d/graphics/LineComponent3D.hpp"
#include "3d/graphics/LodGroupComponent3D.hpp"
#include "3d/graphics/MaterialFile3D.hpp"
#include "3d/graphics/MaterialTrack3D.hpp"
#include "3d/graphics/Materials3DService.hpp"
#include "3d/graphics/MeshComponent3D.hpp"
#include "3d/graphics/Meshes3DService.hpp"
#include "3d/graphics/ModelCopies3D.hpp"
#include "3d/graphics/ModelExporter3D.hpp"
#include "3d/graphics/ModelInstancer3D.hpp"
#include "3d/graphics/ModelMedia3D.hpp"
#include "3d/graphics/ModelNodes3D.hpp"
#include "3d/graphics/ModelPrefabs3D.hpp"
#include "3d/graphics/ModelView3D.hpp"
#include "3d/graphics/Models3DService.hpp"
#include "3d/graphics/NodeDrawings3D.hpp"
#include "3d/graphics/Parameters3DService.hpp"
#include "3d/graphics/Passes3DService.hpp"
#include "3d/graphics/PickSources3DService.hpp"
#include "3d/graphics/PointCloudComponent3D.hpp"
#include "3d/graphics/PointCloudKit3D.hpp"
#include "3d/graphics/PointComponent3D.hpp"
#include "3d/graphics/PointerComponent3D.hpp"
#include "3d/graphics/PostEffects3DService.hpp"
#include "3d/graphics/ReflectionProbeComponent3D.hpp"
#include "3d/graphics/RenderWorldPart3D.hpp"
#include "3d/graphics/RenderWorlds3DService.hpp"
#include "3d/graphics/SoundTrack3D.hpp"
#include "3d/graphics/SpriteComponent3D.hpp"
#include "3d/graphics/StrokeKit3D.hpp"
#include "3d/graphics/SvgExporter3D.hpp"
#include "3d/graphics/TextComponent3D.hpp"
#include "3d/graphics/TimeOfDayComponent3D.hpp"
#include "3d/graphics/ToneMappings3DService.hpp"
#include "3d/graphics/VideoTrack3D.hpp"
#include "3d/graphics/ViewEffects3DService.hpp"
#include "3d/graphics/Views3DService.hpp"
#include "3d/graphics/VisibilityComponent3D.hpp"
#include "3d/graphics/VolumeComponent3D.hpp"
#include "3d/graphics/VolumeKit3D.hpp"
#include "3d/graphics/WaterKit3D.hpp"
#include "3d/graphics/WorldInspector3D.hpp"
#include "3d/graphics/WorldPointers3D.hpp"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/gltf/Gltf3DPlugin.hpp"
#include "haylen/3d/gltf/GltfExtensions3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/ModelSounds3D.hpp"
#include "haylen/3d/graphics/PickSources3DClient.hpp"
#include "haylen/3d/graphics/SceneTransition3D.hpp"
#include "haylen/3d/graphics/VertexAnimation3D.hpp"
#include "haylen/3d/graphics/VertexAnimationData3D.hpp"
#include "haylen/3d/lighting/LightProfile3D.hpp"
#include "haylen/3d/nodes/BehaviorPlayer3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/animation/TracksClient.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Decoders.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/BuiltInName.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/NamedRegistry.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/StartHolds.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/Profiler.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/GestureRecognizer.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/ScreenPointers.hpp"
#include "haylen/nodes/World.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/Displays.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/SurfacesClient.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/tools/FilePreviews.hpp"
#include "haylen/xr/Session.hpp"
#include "haylen/xr/Xr.hpp"

namespace haylen::graphics3d {

Graphics3DPlugin::Graphics3DPlugin() : guiPanelsService(std::make_unique<GuiPanels3DService>(*this)), materialsService(std::make_unique<Materials3DService>()), meshesService(std::make_unique<Meshes3DService>()), modelsService(std::make_unique<Models3DService>(*this, *meshesService, *materialsService)), lightProbesService(std::make_unique<LightProbes3DService>(*this)), lightProfilesService(std::make_unique<LightProfiles3DService>()), renderWorldsService(std::make_unique<RenderWorlds3DService>(*this, *meshesService, *modelsService, *materialsService, *lightProfilesService)), camerasService(std::make_unique<Cameras3DService>(*this)), viewsService(std::make_unique<Views3DService>(renderer, *renderWorldsService, *camerasService, *materialsService)), parametersService(std::make_unique<Parameters3DService>(renderer)), passesService(std::make_unique<Passes3DService>(renderer, *materialsService)), postEffectsService(std::make_unique<PostEffects3DService>(renderer)), toneMappingsService(std::make_unique<ToneMappings3DService>(renderer)), antialiasingsService(std::make_unique<Antialiasings3DService>(renderer)), viewEffectsService(std::make_unique<ViewEffects3DService>(renderer)), pickSourcesService(std::make_unique<PickSources3DService>(renderer, *renderWorldsService)), behaviorOperationsService(std::make_unique<BehaviorOperations3DService>(behaviorOperations)), cameraControls(std::make_unique<core::NamedRegistry<CameraControls3DProvider, CameraControl3DClient>>("camera control", "film-set.Dolly", CameraControls3DClient::kName)) {}

Graphics3DPlugin::~Graphics3DPlugin() = default;

void Graphics3DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.graphics3d");
    definition.setName("3D graphics");
    definition.provide(*this);
    definition.provide(renderer);
    definition.provide(GuiPanels3DClient::kName, guiPanelsService->getObject());
    definition.provide(Materials3DClient::kName, materialsService->getObject());
    definition.provide(Meshes3DClient::kName, meshesService->getObject());
    definition.provide(Models3DClient::kName, modelsService->getObject());
    definition.provide(lighting3d::LightProbes3DClient::kName, lightProbesService->getObject());
    definition.provide(lighting3d::LightProfiles3DClient::kName, lightProfilesService->getObject());
    definition.provide(RenderWorlds3DClient::kName, renderWorldsService->getObject());
    definition.provide(Cameras3DClient::kName, camerasService->getObject());
    definition.provide(Views3DClient::kName, viewsService->getObject());
    definition.provide(Parameters3DClient::kName, parametersService->getObject());
    definition.provide(Passes3DClient::kName, passesService->getObject());
    definition.provide(PostEffects3DClient::kName, postEffectsService->getObject());
    definition.provide(ToneMappings3DClient::kName, toneMappingsService->getObject());
    definition.provide(Antialiasings3DClient::kName, antialiasingsService->getObject());
    definition.provide(ViewEffects3DClient::kName, viewEffectsService->getObject());
    definition.provide(PickSources3DClient::kName, pickSourcesService->getObject());
    definition.provide(BehaviorOperations3DClient::kName, behaviorOperationsService->getObject());
    definition.provide(CameraControls3DClient::kName, cameraControls->getObject());
    definition.require(core::LifetimesClient::kName, lifetimesObject);
    definition.require(graphics::Viewport::kService, viewportObject);
    definition.require(graphics::ImageDecoders::kService, imageDecodersObject);
    definition.require(input::Input::kService, inputObject);
    definition.require(gltf::Gltf3DPlugin::kService, gltfObject);
    definition.readSection(kSection);
    definition.require(nodes::NodesPlugin::kService, nodesObject, core::PluginDefinition::Need::Optional);
    definition.require(debug::DrawingsClient::kName, drawingsObject, core::PluginDefinition::Need::Optional);
    definition.require(animation3d::Animation3DPlugin::kService, animationObject, core::PluginDefinition::Need::Optional);
    definition.require(animation::TracksClient::kName, tracksObject, core::PluginDefinition::Need::Optional);
    definition.require(ui::Ui::kService, uiObject, core::PluginDefinition::Need::Optional);
    definition.require(ui::SurfacesClient::kName, surfacesObject, core::PluginDefinition::Need::Optional);
    definition.require(text::FontLibrary::kService, fontsObject, core::PluginDefinition::Need::Optional);
    definition.require(audio::MixerClient::kName, mixerObject, core::PluginDefinition::Need::Optional);
    definition.require(audio::Decoders::kService, soundDecodersObject, core::PluginDefinition::Need::Optional);
    definition.hook<&Graphics3DPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&Graphics3DPlugin::beginFrame>(core::Stages::kPreUpdate, {.before = {"haylen.text", "haylen.video"}, .after = {}});
    definition.hook<&Graphics3DPlugin::runBehaviors>(core::Stages::kUpdate, {.before = {"haylen.animation3d"}, .after = {"haylen.nodes"}});
    definition.hook<&Graphics3DPlugin::moveSounds>(core::Stages::kLateUpdate, {.before = {}, .after = {"haylen.nodes"}});
    definition.hook<&Graphics3DPlugin::syncMeshes>(core::Stages::kPrepareRender);
    definition.hook<&Graphics3DPlugin::renderOverlay>(core::Stages::kOverlay, {.before = {"haylen.content", "haylen.debug"}, .after = {}});
    definition.hook<&Graphics3DPlugin::finishFrame>(core::Stages::kEndFrame);
}

// The shader packages of 3D start reading once the app uses 3D, so an app that never draws 3D reads none.
void Graphics3DPlugin::start(core::Engine& engine) {
    const core::AppConfig& config = engine.getConfig();
    const auto written = config.sections.find(kSection);
    const core::Json section = written != config.sections.end() ? written->second : core::Json::object();
    settings = RenderSettings3D::readSection(core::JsonReader::fromSection(section, io::Path::kAppConfigFile, kSection), Quality3D::getDefault(engine.getGraphics().getGpu().getCapabilities()));

    for (const std::string_view feature : {Features3D::kContours, Features3D::kMorphTargets, Features3D::kWireframes}) {
        if (!settings.features.has(feature)) {
            engine.getGraphics().leaveOut(feature);
        }
    }

    // An app without shader packages of its own draws with the features that it and the app around it both keep, and the meshes above still hold what the app keeps, so a draw that lacks a feature of the other app names that app.
    if (const core::Engine::ShaderHost* host = engine.getShaderHost()) {
        settings.features = settings.features.borrowingFrom(Features3D::readSection(host->settings), host->app);
    }

    engine.getTypes().add<Material3D>();
    engine.getTypes().add<Mesh3D>();
    engine.getTypes().add<Model3D>();
    engine.getTypes().add<lighting3d::LightProbes3D>();
    engine.getTypes().add<lighting3d::LightProfile3D>();
    engine.getTypes().add<RenderWorld3D>();
    engine.getTypes().add<Camera3D>();
    shaders = std::make_unique<Shaders3D>(settings.features, engine.getPackage(), engine.getJobs(), engine.getGraphics());

    // A script asks for the shaders of its materials as it starts, before any frame, which only the index of the packages answers.
    if (shaders->isWaitingForIndex()) {
        indexHold = std::make_unique<core::LifetimeSource>();
        engine.getStartHolds().hold({.owner = indexHold->getLifetime(), .seconds = kIndexSeconds, .reason = "the index of the shaders of 3D"});
    }

    graphics::FrameComposer& composer = engine.getFrameComposer();
    renderer.start(engine.getGraphics(), engine.getJobs(), composer, *shaders, settings);
    composer.addSource(renderer);
    guiPanelsService->start(engine, ui::SurfacesClient(surfacesObject));
    materialsService->start(engine);
    meshesService->start(engine);
    modelsService->start(engine);
    lightProbesService->start(engine);
    lightProfilesService->start(engine);
    renderWorldsService->start(engine);
    camerasService->start(engine);
    viewsService->start(engine);
    passesService->start(engine);
    postEffectsService->start(engine);
    toneMappingsService->start(engine);
    antialiasingsService->start(engine);
    viewEffectsService->start(engine);
    pickSourcesService->start(engine);
    behaviorOperationsService->start(engine);
    cameraControls->start(core::LifetimesClient(lifetimesObject));
    renderer.setDrawings(debug::DrawingsClient(drawingsObject), core::LifetimesClient(lifetimesObject));
    // The views of 3D offer their draws to the picking of the debug plugin only in development, as the 2D renderer does, and the debug plugin starts first, since it provides the drawings.
    if (engine.getDevelopmentSession() != nullptr) {
        if (debug::DebugPlugin* debug = engine.findService<debug::DebugPlugin>()) {
            renderer.setPicking(&debug->getPicking());
        }
    }
    addDebugViewCommand(engine);
    extendedRange = engine.getGraphics().getGpu().getDynamicRange().extended;
    renderer.setScreenColorSpace(engine.getGraphics().getGpu().getGamut().displayP3 ? graphics::Texture::ColorSpace::DisplayP3 : graphics::Texture::ColorSpace::Srgb);
    offerTransitions(engine);

    // An app that leaves out the nodes has no trees, so the type joins no registry of component types, and the skinned meshes of an app that leaves out 3D animation have no animators to follow.
    if (animation3d::Animation3DPlugin* animation = engine.findService<animation3d::Animation3DPlugin>()) {
        animators = animation->getAnimatorType();
        boneAttachments = animation->getBoneAttachmentType();
    }

    lodGroups = std::make_shared<LodGroupComponent3D>(engine.getTypes());
    clipGroups = std::make_shared<ClipGroupComponent3D>(engine.getTypes(), [&assets = engine.getAssets()](const std::string& path) { return assets.load<Material3D>("material3d", path); });
    mesh = std::make_shared<MeshComponent3D>(engine.getTypes(), lodGroups, clipGroups, animators);
    environment = std::make_shared<EnvironmentComponent3D>(engine.getTypes(), mesh);
    light = std::make_shared<LightComponent3D>(engine.getTypes(), mesh, engine.getAssets());
    decal = std::make_shared<DecalComponent3D>(engine.getTypes(), mesh, engine.getAssets());
    reflectionProbe = std::make_shared<ReflectionProbeComponent3D>(engine.getTypes(), mesh);
    lightProbeGrid = std::make_shared<LightProbeGridComponent3D>(engine.getTypes(), mesh);
    timeOfDay = std::make_shared<TimeOfDayComponent3D>(engine.getTypes(), light);
    fogVolume = std::make_shared<FogVolumeComponent3D>(engine.getTypes(), mesh);
    camera = std::make_shared<CameraComponent3D>(engine.getTypes(), [this] { return makeCamera(); });
    behavior = std::make_shared<BehaviorComponent3D>(engine.getTypes(), renderer, behaviorOperations);
    billboards = std::make_shared<BillboardKit3D>(engine.getGraphics(), *shaders);
    sprites = std::make_shared<SpriteComponent3D>(engine.getTypes(), mesh, billboards, engine.getAssets(), engine.getGraphics());
    strokes = std::make_shared<StrokeKit3D>(engine.getGraphics(), *shaders);
    waters = std::make_shared<WaterKit3D>(engine.getGraphics(), engine.getFrameComposer(), *shaders);
    volumeKit = std::make_shared<VolumeKit3D>(engine.getGraphics(), *shaders);
    cloudKit = std::make_shared<PointCloudKit3D>(engine.getGraphics(), engine.getJobs(), *shaders, settings.maxPoints);
    lines = std::make_shared<LineComponent3D>(engine.getTypes(), mesh, strokes);
    points = std::make_shared<PointComponent3D>(engine.getTypes(), mesh, strokes, engine.getAssets(), engine.getGraphics());
    volumes = std::make_shared<VolumeComponent3D>(engine.getTypes(), mesh, volumeKit, engine.getAssets());
    pointClouds = std::make_shared<PointCloudComponent3D>(engine.getTypes(), mesh, cloudKit);
    fonts = engine.findService<text::FontLibrary>();
    if (fonts != nullptr) {
        texts = std::make_shared<TextComponent3D>(engine.getTypes(), mesh, billboards, engine.getAssets(), *fonts);
    }

    if (ui::Ui* ui = engine.findService<ui::Ui>()) {
        worldPointers = std::make_shared<WorldPointers3D>(engine, engine.findService<nodes::ScreenPointers>());
        panels = std::make_shared<GuiPanels3D>(engine, *ui, billboards, worldPointers, getLifetime());
        guiPanels = std::make_shared<GuiPanelComponent3D>(engine.getTypes(), mesh, panels);
    }

    nodePointers = std::make_shared<PointerComponent3D>(engine.getTypes(), mesh);
    visibility = std::make_shared<VisibilityComponent3D>(engine.getTypes(), mesh);
    meshPicks = renderer.addPickSource("mesh", mesh, getLifetime());
    if (nodes::NodesPlugin* plugin = engine.findService<nodes::NodesPlugin>()) {
        plugin->getComponentTypes().add(mesh);
        plugin->getComponentTypes().add(lodGroups);
        plugin->getComponentTypes().add(clipGroups);
        plugin->getComponentTypes().add(environment);
        plugin->getComponentTypes().add(light);
        plugin->getComponentTypes().add(decal);
        plugin->getComponentTypes().add(reflectionProbe);
        plugin->getComponentTypes().add(lightProbeGrid);
        plugin->getComponentTypes().add(timeOfDay);
        plugin->getComponentTypes().add(fogVolume);
        plugin->getComponentTypes().add(camera);
        plugin->getComponentTypes().add(behavior);
        plugin->getComponentTypes().add(sprites);
        plugin->getComponentTypes().add(lines);
        plugin->getComponentTypes().add(points);
        plugin->getComponentTypes().add(volumes);
        plugin->getComponentTypes().add(pointClouds);
        plugin->getComponentTypes().add(nodePointers);
        plugin->getComponentTypes().add(visibility);
        if (texts) {
            plugin->getComponentTypes().add(texts);
        }

        if (guiPanels) {
            plugin->getComponentTypes().add(guiPanels);
        }

        if (debug::DebugPlugin* debug = engine.findService<debug::DebugPlugin>()) {
            addNodeDrawers(*plugin);
            worldInspector = std::make_shared<WorldInspector3D>(*plugin, engine.getTypes(), mesh, light);
            debug->getInspector().addRoot(std::string(WorldInspector3D::kName), worldInspector, getLifetime());
        }
    }

    const ModelInstancer3D::Types types{.mesh = mesh, .animator = animators, .boneAttachment = boneAttachments, .camera = camera, .light = light, .behavior = behavior, .lines = lines, .points = points, .lightProbeGrid = lightProbeGrid, .reflectionProbe = reflectionProbe, .pointCloud = pointClouds};
    media = std::make_unique<ModelMedia3D>(engine, audio::MixerClient(mixerObject));
    copies = std::make_unique<ModelCopies3D>(types, *media);
    behavior->setCopies(copies.get(), media.get(), types);
    nodePointers->connect(behavior, copies.get(), worldPointers);
    const animation::TracksClient tracks(tracksObject);
    if (tracks.isPresent()) {
        materialTrack = std::make_unique<MaterialTrack3D>(*copies);
        tracks.add(animation3d::Clip3D::kMaterialTrack, materialTrack->getClient(), getOwner());
        videoTrack = std::make_unique<VideoTrack3D>(media->videos);
        tracks.add(animation3d::Clip3D::kVideoTrack, videoTrack->getClient(), getOwner());
        soundTrack = std::make_unique<SoundTrack3D>(media->voices);
        tracks.add(animation3d::Clip3D::kSoundTrack, soundTrack->getClient(), getOwner());
    }

    if (nodes::NodesPlugin* plugin = engine.findService<nodes::NodesPlugin>()) {
        prefabs = std::make_unique<ModelPrefabs3D>(*plugin, engine.getAssets(), *copies);
        plugin->getPrefabKinds().add(prefabs->makeKind(), getLifetime());
    }

    addModelType(engine);
    addLightProfileType(engine);
    addVertexAnimationType(engine);
    addMaterialType(engine, getLifetime());
    addSplatsType(engine);
    addVolumeType(engine);
    addModelViews(engine);
}

void Graphics3DPlugin::addDebugViewCommand(core::Engine& engine) {
    debug::DebugPlugin* const debug = engine.findService<debug::DebugPlugin>();
    if (debug == nullptr) {
        return;
    }

    // clang-format off
    debug->getConsole().addCommand({
        .name = "debugView",
        .help = "Shows a value of the surfaces of 3D in place of their light in every view, such as \"wireframe\", \"overdraw\" or \"roughness\", or their light again with \"none\". Without a name it lists the views.",
        .parameters = {{.kind = debug::Console::Kind::String, .optional = true}},
        .handler = [this](const core::Json& arguments) { return runDebugViewCommand(arguments); },
    }, getLifetime());
    // clang-format on
}

std::string Graphics3DPlugin::runDebugViewCommand(const core::Json& arguments) {
    using Names = core::EnumNames<DebugView3D>;
    std::string names;
    for (const auto& [name, view] : Names::kNames) {
        names += std::format("{}\"{}\"", names.empty() ? "" : view == Names::kNames.back().second ? " or " : ", ", name);
    }

    if (arguments.empty()) {
        return std::format("The debug view of 3D is \"{}\". Name {} to show another one.", Names::name(renderer.getDebugView()), names);
    }

    const std::string& asked = arguments[0].get_ref<const std::string&>();
    const std::optional<DebugView3D> view = Names::fromName(asked);
    if (!view) {
        throw std::invalid_argument(std::format("The debug view \"{}\" is unknown. Name {}.", asked, names));
    }

    renderer.setDebugView(*view);
    return *view == DebugView3D::None ? "The views of 3D show the light of their surfaces." : std::format("The views of 3D show \"{}\".", asked);
}

void Graphics3DPlugin::addNodeDrawers(nodes::NodesPlugin& plugin) {
    renderer.addDebugDrawer("skeletons3d", [this](DebugDraw3D& draw) { mesh->drawSkeletons(draw, kDrawnNodesColor); }, getLifetime());
    // clang-format off
    renderer.addDebugDrawer("cameras3d", [this, &plugin](DebugDraw3D& draw) {
        forEachDrawnTree(plugin, draw, [this, &draw](nodes::NodeTree& tree) { camera->drawCameras(tree, draw, kDrawnNodesColor); });
    }, getLifetime());
    renderer.addDebugDrawer("paths3d", [this, &plugin](DebugDraw3D& draw) {
        forEachDrawnTree(plugin, draw, [&draw](nodes::NodeTree& tree) { NodeDrawings3D::drawPaths(tree, draw, kDrawnNodesColor); });
    }, getLifetime());
    renderer.addDebugDrawer("markers3d", [this, &plugin](DebugDraw3D& draw) {
        forEachDrawnTree(plugin, draw, [&draw](nodes::NodeTree& tree) { NodeDrawings3D::drawMarkers(tree, draw); });
    }, getLifetime());
    // clang-format on
}

void Graphics3DPlugin::forEachDrawnTree(nodes::NodesPlugin& plugin, const DebugDraw3D& draw, const std::function<void(nodes::NodeTree&)>& body) const {
    // clang-format off
    plugin.forEachTree(false, [this, &draw, &body](nodes::NodeTree& tree) {
        const std::shared_ptr<RenderWorld3D> world = tree.getDimension() == nodes::Dimension::ThreeD ? mesh->find(static_cast<nodes3d::NodeTree3D&>(tree)) : nullptr;
        if (world && world == draw.getWorld()) {
            body(tree);
        }
    });
    // clang-format on
}

// The model views join the UI of an app that keeps the UI and the nodes, whose worlds hold the model of each view.
void Graphics3DPlugin::addModelViews(core::Engine& engine) {
    ui::Ui* ui = engine.findService<ui::Ui>();
    if (ui == nullptr || engine.findService<nodes::NodesPlugin>() == nullptr) {
        return;
    }

    ui::ComponentRegistry& components = ui->getComponents();
    const std::string kind = core::BuiltInName::write(ModelView3D::kKind);
    modelViews = components.add<ModelView3D>(kind, [&engine] { return std::make_unique<ModelView3D>(engine); }, getLifetime());
    modelPreviews = components.getFilePreviews().add("model3d", {.kind = kind, .property = "model"}, getLifetime());
}

// A model decodes its images and builds its meshes on a worker and makes its textures, materials and meshes on the frame thread one at a time within the upload budget of each frame, so a large model loads over the frames that follow without a long frame, and its load finishes once the last of them is made. It reads the extensions that Haylen knows and the ones that the app and its plugins added to `gltf::GltfExtensions3D`, whose readers run on the worker that reads the file. A file that hot reload reads again changes the model and the copies of it that the app placed in place, through `ModelCopies3D`.
void Graphics3DPlugin::addModelType(core::Engine& engine) {
    graphics::Device& device = engine.getGraphics();
    const graphics::ImageDecoders& decoders = engine.getService<graphics::ImageDecoders>();
    const audio::Decoders* sounds = engine.findService<audio::Decoders>();
    const gltf::GltfExtensions3D& extensions = engine.getService<gltf::Gltf3DPlugin>().getExtensions();
    core::JobSystem& jobs = engine.getJobs();
    // clang-format off
    const auto readOptions = [features = settings.features, sounds, &jobs, language = device.getGpu().getLanguage()](const assets::Manager::Request& request) {
        ModelData3D::Options options = readModelOptions(request.options, features, sounds, &jobs);
        options.language = language;
        return options;
    };
    engine.getAssets().addType<Model3D, Model3D::Upload, Model3D>({
        .name = "model3d",
        .extensions = {".glb", ".gltf"},
        .options = {"keepData", "mergeStatic", "barycentrics", "edgeAngle", "proceduralSize", "anisotropy", "stream", "limits"},
        .guards = {"limits"},
        .normalize = [](const core::Json& options) {
            const ModelData3D::Options read = readModelOptions(options, {});
            const MeshTools3D::BarycentricOptions edges = read.barycentrics.value_or(MeshTools3D::BarycentricOptions{});
            core::Json normalized{{"keepData", read.keepData}, {"mergeStatic", read.mergeStatic}, {"barycentrics", read.barycentrics.has_value()}, {"edgeAngle", edges.edgeAngle}, {"proceduralSize", read.proceduralSize}, {"stream", readsInRanges(options)}};
            if (read.anisotropy) {
                normalized["anisotropy"] = *read.anisotropy;
            }

            if (options.contains("limits")) {
                normalized["limits"] = options["limits"];
            }

            return normalized;
        },
        .decode = [capabilities = device.getGpu().getCapabilities(), &decoders, &extensions, readOptions](assets::Manager::Request& request) {
            const gltf::GltfDocument3D document = readDocument(request, extensions);
            return Model3D::Upload(ModelData3D::fromGltf(document, capabilities, decoders, readOptions(request)), capabilities, request.inMemory);
        },
        .finalize = [](Model3D::Upload upload, const assets::Manager::Request&) {
            warnOfSkippedParts(upload.getData());
            return std::make_shared<Model3D>(upload.finish());
        },
        .view = [](std::shared_ptr<Model3D> model) { return Model3D::share(std::move(model)); },
        .streams = [](const core::Json& options) { return readsInRanges(options); },
        .reload = [this, &engine, &device, &decoders, &extensions, readOptions](const std::shared_ptr<Model3D>& model, assets::Manager::Request& request) {
            const gltf::GltfDocument3D document = readDocument(request, extensions);
            ModelData3D data = ModelData3D::fromGltf(document, device.getGpu().getCapabilities(), decoders, readOptions(request));
            copies->reload(*model, createModel(device, std::move(data)), engine.findService<nodes::NodesPlugin>());
            if (prefabs) {
                prefabs->reload(request.path);
            }
        },
        .restore = [&device](const std::shared_ptr<Model3D>& model, const std::shared_ptr<Model3D>& made) { model->restore(device, *made); },
        .upload = [this, &device](Model3D::Upload& upload, const assets::Manager::Request&) { return upload.step(device, getShaders()); },
    }, getLifetime());
    engine.getAssets().addKind<Model3D, Model3D>("model3d", engine.getTypes(), [](const Model3D& model, const assets::Manager::Request&) {
        return model.isValid() ? std::make_shared<Model3D>(model) : nullptr;
    }, [this, &engine](const std::shared_ptr<Model3D>& model, const std::shared_ptr<Model3D>& made, const assets::Manager::Request& request) {
        copies->reload(*model, *made, engine.findService<nodes::NodesPlugin>());
        if (prefabs) {
            prefabs->reload(request.path);
        }
    });
    // clang-format on
}

// A profile reads the text of its IES file on a worker, and the lights that shine by it keep the profile they took, so a file that changes reaches the lights that load it again.
void Graphics3DPlugin::addLightProfileType(core::Engine& engine) {
    // clang-format off
    engine.getAssets().addType<lighting3d::LightProfile3D, lighting3d::LightProfile3D, lighting3d::LightProfile3D>({
        .name = "lightProfile3d",
        .extensions = {".ies"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) {
            const std::string_view text(reinterpret_cast<const char*>(request.bytes.data()), request.bytes.size());
            return lighting3d::LightProfile3D::fromIes(text, request.path);
        },
        .finalize = [](lighting3d::LightProfile3D profile, const assets::Manager::Request&) { return std::make_shared<lighting3d::LightProfile3D>(std::move(profile)); },
        .view = [](const std::shared_ptr<lighting3d::LightProfile3D>& profile) { return *profile; },
    }, getLifetime());
    // clang-format on
}

// An animation reads its file on a worker and makes its mesh and the texture of its frames on the frame thread. The instances that play it keep the animation they took, so a file that changes reaches those that load it again.
void Graphics3DPlugin::addVertexAnimationType(core::Engine& engine) {
    graphics::Device& device = engine.getGraphics();
    // clang-format off
    engine.getAssets().addType<VertexAnimation3D, VertexAnimationData3D, VertexAnimation3D>({
        .name = "vertexAnimation3d",
        .extensions = {".vertexanimation"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) { return VertexAnimationData3D::decode(request.bytes, request.path); },
        .finalize = [&device](VertexAnimationData3D data, const assets::Manager::Request& request) { return std::make_shared<VertexAnimation3D>(VertexAnimation3D::create(device, data, request.path)); },
        .view = [](std::shared_ptr<VertexAnimation3D> animation) { return VertexAnimation3D::share(std::move(animation)); },
    }, getLifetime());
    // clang-format on
}

// A material file reads on a worker, its textures, images and shader load as assets of their own before the material is made on the frame thread, and a file that hot reload reads again changes the material in place, so every handle of it shows the new file, while a file that no longer reads keeps the material as it was.
void Graphics3DPlugin::addMaterialType(core::Engine& engine, core::Lifetime owner) {
    assets::Manager& manager = engine.getAssets();
    graphics::Device& device = engine.getGraphics();
    // clang-format off
    manager.addType<Material3D, MaterialFile3D, Material3D>({
        .name = "material3d",
        .extensions = {".material3d"},
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) { return MaterialFile3D::read(request.bytes, request.path); },
        .finalize = [this, &manager, &device](MaterialFile3D file, const assets::Manager::Request& request) {
            return std::make_shared<Material3D>(file.create(manager, device, getShaders(), request.path));
        },
        .view = [](std::shared_ptr<Material3D> material) { return Material3D::share(std::move(material)); },
        .reload = [this, &manager, &device](const std::shared_ptr<Material3D>& material, assets::Manager::Request& request) {
            const MaterialFile3D file = MaterialFile3D::read(request.bytes, request.path);
            material->assign(file.create(manager, device, getShaders(), request.path));
        },
        .dependencies = [](const MaterialFile3D& file, const assets::Manager::Request&) { return file.getDependencies(); },
    }, std::move(owner));
    // clang-format on
}

// A cloud decodes its file and packs its images on a worker and makes them on the frame thread one at a time within the upload budget of each frame. A file that changes reaches the instances that take the cloud of a new load.
void Graphics3DPlugin::addSplatsType(core::Engine& engine) {
    graphics::Device& device = engine.getGraphics();
    // clang-format off
    engine.getAssets().addType<Splats3D, Splats3D::Upload, Splats3D>({
        .name = "splats3d",
        .extensions = {".spz"},
        .options = {"colorSpace", "axes"},
        .normalize = [](const core::Json& options) {
            const SplatOptions read = readSplatOptions(options);
            return core::Json{{"colorSpace", core::EnumNames<SplatData3D::ColorSpace>::name(read.colorSpace)}, {"axes", core::EnumNames<SplatData3D::Axes>::name(read.axes)}};
        },
        .decode = [capabilities = device.getGpu().getCapabilities()](assets::Manager::Request& request) {
            const SplatOptions options = readSplatOptions(request.options);
            SplatData3D data = SplatData3D::fromSpz(request.bytes, request.path, options.axes);
            data.colorSpace = options.colorSpace;
            return Splats3D::Upload(data, capabilities, {.label = request.path});
        },
        .finalize = [](Splats3D::Upload upload, const assets::Manager::Request&) { return std::make_shared<Splats3D>(upload.finish()); },
        .view = [](const std::shared_ptr<Splats3D>& splats) { return *splats; },
        .upload = [&device](Splats3D::Upload& upload, const assets::Manager::Request&) { return upload.step(device); },
    }, getLifetime());
    // clang-format on
}

// A volume keeps its values on the CPU, which the volumes that show it, their rays and scripts read.
void Graphics3DPlugin::addVolumeType(core::Engine& engine) {
    const graphics::ImageDecoders& decoders = engine.getService<graphics::ImageDecoders>();
    // clang-format off
    engine.getAssets().addType<std::shared_ptr<VolumeData3D>, std::shared_ptr<VolumeData3D>, VolumeData3D>({
        .name = "volume3d",
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [capabilities = engine.getGraphics().getGpu().getCapabilities(), &decoders](assets::Manager::Request& request) {
            return VolumeData3D::fromImage(graphics::TextureImage::decode(request.bytes, {}, capabilities, decoders, request.path), request.path);
        },
        .finalize = [](std::shared_ptr<VolumeData3D> data, const assets::Manager::Request&) { return data; },
        .view = [](std::shared_ptr<VolumeData3D> data) { return data; },
    }, getLifetime());
    // clang-format on
}

bool Graphics3DPlugin::readsInRanges(const core::Json& options) {
    bool stream = false;
    core::JsonReader::fromSubject(options, "options of the asset type \"model3d\"").readInto("stream", stream);
    return stream;
}

// A model that streams reads its file in ranges and leaves the images of KTX2, the finer levels of its meshes and the points of its large clouds there.
gltf::GltfDocument3D Graphics3DPlugin::readDocument(const assets::Manager::Request& request, const gltf::GltfExtensions3D& extensions) {
    const bool streamed = request.reader != nullptr;
    const ModelData3D::Options options = readModelOptions(request.options, Features3D{});
    gltf::GltfReader3D reader = streamed ? gltf::GltfReader3D::open(*request.package, request.path, request.reader, options.limits, extensions.getSet()) : gltf::GltfReader3D::open(*request.package, request.path, request.bytes, options.limits, extensions.getSet());
    request.expect(reader.getExternalFiles());
    if (streamed) {
        reader.loadResources({.images = true, .meshes = !options.keepData, .points = true});
    } else {
        reader.loadResources();
    }

    return reader.finish();
}

ModelData3D::Options Graphics3DPlugin::readModelOptions(const core::Json& options, const Features3D& features, const audio::Decoders* sounds, core::JobSystem* jobs) {
    const core::JsonReader reader = core::JsonReader::fromSubject(options, "options of the asset type \"model3d\"");
    ModelData3D::Options read{.contours = features.has(Features3D::kContours), .soundDecoders = sounds, .jobs = jobs, .limits = gltf::LimitOptions3D::read(reader)};
    reader.readInto("keepData", read.keepData);
    reader.readInto("mergeStatic", read.mergeStatic);
    reader.readInto("proceduralSize", read.proceduralSize);
    read.anisotropy = graphics::TextureAssetOptions::readAnisotropy(options);
    bool barycentrics = false;
    reader.readInto("barycentrics", barycentrics);
    MeshTools3D::BarycentricOptions edges;
    reader.readInto("edgeAngle", edges.edgeAngle);
    if (barycentrics && features.has(Features3D::kWireframes)) {
        read.barycentrics = edges;
    }

    return read;
}

Graphics3DPlugin::SplatOptions Graphics3DPlugin::readSplatOptions(const core::Json& options) {
    const core::JsonReader reader = core::JsonReader::fromSubject(options, "options of the asset type \"splats3d\"");
    SplatOptions read;
    reader.readInto("colorSpace", read.colorSpace);
    reader.readInto("axes", read.axes);
    return read;
}

Model3D Graphics3DPlugin::createModel(graphics::Device& device, ModelData3D data) const {
    warnOfSkippedParts(data);
    return Model3D::create(device, getShaders(), std::move(data));
}

void Graphics3DPlugin::warnOfSkippedParts(const ModelData3D& data) {
    if (data.skippedVideos > 0) {
        core::Log::warning("The materials of the model \"{}\" play {} videos in the maps of their layers, such as a clearcoat or a sheen, where Haylen shows the image of the texture. Play the video in the base color, the metallic and roughness, the normal, the occlusion or the emissive texture to see it.", data.file, data.skippedVideos);
    }

    for (const std::vector<std::string>* notes : {&data.proceduralNotes, &data.soundNotes}) {
        for (const std::string& sentence : *notes) {
            core::Log::warning("{}", sentence);
        }
    }

    if (data.skippedPrimitives > 0) {
        core::Log::warning("The model \"{}\" holds {} primitives of points or lines, which a model draws only in a mesh without a skin, morph targets, levels of detail and copies. Make them triangles in the tool that made the file to draw them there.", data.file, data.skippedPrimitives);
    }

    if (data.skippedChannels > 0) {
        core::Log::warning("The animations of the model \"{}\" hold {} channels that its clips do not play, which animate what Haylen does not read, such as the aspect ratio of a camera or a property of an extension of another vendor.", data.file, data.skippedChannels);
    }
}

nodes3d::Node3D Graphics3DPlugin::instantiate(const Model3D& model, nodes3d::NodeTree3D& tree, const nodes3d::Node3D& parent, nodes3d::NodeProperties3D properties) {
    return copies->instantiate(model, tree, parent, std::move(properties), std::nullopt);
}

nodes3d::Node3D Graphics3DPlugin::instantiate(const Model3D& model, nodes3d::NodeTree3D& tree, const nodes3d::Node3D& parent, nodes3d::NodeProperties3D properties, std::string_view scene) {
    return copies->instantiate(model, tree, parent, std::move(properties), ModelCopies3D::requireScene(model, scene));
}

// A window without an area, such as one that is minimized, gives the cameras a square view.
void Graphics3DPlugin::encodeModel(core::Engine& engine, std::span<const nodes3d::Node3D> nodes, const ModelExport3D& options, ModelExport3D::Callback done, core::Lifetime owner) {
    checkRunning();
    const math::Vec2 size = engine.getWindow().getFramebufferSize();
    const float aspect = size.x > 0.0F && size.y > 0.0F ? size.x / size.y : 1.0F;
    ModelExporter3D::encode({.device = engine.getGraphics(), .jobs = engine.getJobs(), .copies = *copies, .voices = media->voices, .types = copies->getTypes(), .aspect = aspect, .draco = engine.findService<gltf::DracoEncoder3D>()}, nodes, options, std::move(done), std::move(owner));
}

// The nodes hand their meshes and places to the world first, so the image shows what the script changed in this frame.
void Graphics3DPlugin::encodeSvg(core::Engine& engine, const RenderWorld3D& world, const Camera3D& viewer, const SvgExport3D& options, SvgExport3D::Callback done, core::Lifetime owner) {
    checkRunning();
    mesh->sync();
    SvgExporter3D::encode(engine.getJobs(), *mesh, world, viewer, options, std::move(done), std::move(owner));
}

void Graphics3DPlugin::setMaterialVariant(const nodes3d::Node3D& root, std::string_view variant) {
    copies->setVariant(root, variant);
}

const std::string& Graphics3DPlugin::getMaterialVariant(const nodes3d::Node3D& root) const {
    return copies->getVariant(root);
}

void Graphics3DPlugin::checkCopy(const nodes3d::Node3D& root) const {
    if (!copies->findPlaced(root)) {
        throw std::invalid_argument("The node is not the root of a copy of a model that lives. Pass the node that \"instantiate\" returned.");
    }
}

std::vector<std::shared_ptr<graphics::Video>> Graphics3DPlugin::getVideos(const nodes3d::Node3D& root) const {
    checkCopy(root);
    return media->videos.getVideos(ModelRoot3D::of(root));
}

std::shared_ptr<ModelSounds3D> Graphics3DPlugin::getSounds(const nodes3d::Node3D& root) const {
    checkCopy(root);
    return media->voices.getSounds(ModelRoot3D::of(root));
}

std::unique_ptr<PluginCameraControl3D> Graphics3DPlugin::createCameraControl(std::string_view name, const Camera3D& from, const std::string& controlSettings) const {
    const auto entry = cameraControls->resolve(name);
    return std::make_unique<PluginCameraControl3D>(entry.client, entry.lifetime, from, controlSettings);
}

// The transitions of 3D read the depth of the scenes in the format of 3D views, where the device samples it. The scenes start after the plugins that offer them effects, so the set names no requirement, and an app without scenes plays no transition.
void Graphics3DPlugin::offerTransitions(core::Engine& engine) {
    core::SceneManager* scenes = engine.findService<core::SceneManager>();
    if (scenes == nullptr) {
        return;
    }

    const gpu::Device::PixelFormat format = renderer.getDepthFormat();
    const std::optional<gpu::Device::PixelFormat> depth = engine.getGraphics().getGpu().getCapabilities().getFormat(format).sample ? std::optional(format) : std::nullopt;
    for (const auto& [name, kind] : core::EnumNames<SceneTransition3D::Kind>::kNames) {
        // clang-format off
        transitions.push_back(scenes->addEffect(core::BuiltInName::write(name), [kind, depth](const core::TransitionEffect::Options& options) {
            return std::make_shared<SceneTransition3D>(kind, options, depth);
        }));
        // clang-format on
    }
}

void Graphics3DPlugin::stop(core::Engine& engine) {
    for (core::Connection& transition : transitions) {
        transition.disconnect();
    }

    transitions.clear();
    materialTrack.reset();
    videoTrack.reset();
    soundTrack.reset();
    if (behavior) {
        behavior->setCopies(nullptr, nullptr, {});
    }

    if (nodePointers) {
        nodePointers->stop();
    }

    if (visibility) {
        visibility->stop();
    }

    prefabs.reset();
    copies.reset();
    media.reset();
    worldInspector.reset();
    meshPicks.disconnect();
    passesService->stop();
    postEffectsService->stop();
    toneMappingsService->stop();
    antialiasingsService->stop();
    viewEffectsService->stop();
    pickSourcesService->stop();
    behaviorOperationsService->stop();
    behaviorOperations.removeAdded();
    cameraControls->stop();
    renderWorldsService->stop();
    lightProbesService->stop();
    lightProfilesService->stop();
    camerasService->stop();
    modelsService->stop();
    meshesService->stop();
    materialsService->stop();
    if (renderer.isRunning()) {
        engine.getFrameComposer().removeSource(renderer);
    }

    if (panels) {
        panels->stop();
        worldPointers->stop();
    }

    // What a script holds past the end of the plugin, such as a sprite or lines, draws no more.
    if (billboards) {
        billboards->stop();
    }

    if (strokes) {
        strokes->stop();
    }

    if (waters) {
        waters->stop();
    }

    if (volumeKit) {
        volumeKit->stop();
    }

    if (cloudKit) {
        cloudKit->stop();
    }

    renderer.setPicking(nullptr);
    renderer.stop();
    indexHold.reset();
    shaders.reset();
}

// The exposure adapts in the real time of the frame, so a paused or slowed game still lets an eye adapt, the effects of the lens follow the motion that the person asked the system for and the texts its text size and its contrast, the adaptive quality follows the time of the GPU and the heat of the device, outlines take the density of the window, and the views on the screen map their light to the headroom of the display of the window where the swapchains hold extended range.
void Graphics3DPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    media->videos.update();
    cloudKit->beginFrame();
    renderer.setFrameSeconds(static_cast<float>(engine.getClock().getUnscaledDelta()));
    renderer.setHeat(engine.getSystem().getThermalState(), engine.getSystem().getPowerSaving().value_or(false));
    renderer.setPixelsPerPoint(engine.getWindow().getPixelDensity());
    renderer.setGpuTime(engine.getGraphics().getGpuFrameTime(), getFrameInterval(engine), engine.getProfiler().getLastFrameTime());
    const platform::AccessibilitySettings& accessibility = engine.getAccessibility().getSettings();
    renderer.setReducedMotion(accessibility.reducedMotion);
    billboards->setReading(accessibility.textCurve, accessibility.highContrast);
    renderer.setScreenHeadroom(extendedRange ? engine.getDisplays().getWindowDisplay().headroom : 1.0F);
    const input::GestureRecognizer* gestures = engine.findService<input::GestureRecognizer>();
    nodePointers->beginFrame(engine.getClock().getUnscaledDelta(), input::GestureRecognizer::getActing(gestures, engine.getAccessibility().getSettings().getPressTimes()), ui::GestureArena::chooseSlop(engine.getSystem().getInfo().touchSlop), engine.getWindow().getPixelDensity());

    // Its listeners run code of the app, which may throw, so they come last.
    visibility->beginFrame();
}

// The time that a frame should fit in: the one of the frame rate that the app asks for, or of 60 frames in a second, so a fast display never costs a view its pixels unless the app wants every refresh, and never less than the time between two refreshes. A display that tells no refresh counts as one of 60 hertz. A session of XR that runs paces the frames instead, at the rate of its runtime where it tells one.
double Graphics3DPlugin::getFrameInterval(core::Engine& engine) {
    if (const xr::Xr* xr = engine.findService<xr::Xr>()) {
        for (const std::shared_ptr<xr::Session>& session : xr->getSessions()) {
            const float rate = session->isRunning() ? session->getFrameRate() : 0.0F;
            if (rate > 0.0F) {
                return 1.0 / static_cast<double>(rate);
            }
        }
    }

    const float refresh = engine.getDisplays().getWindowDisplay().refreshRate;
    const double shown = refresh > 0.0F ? static_cast<double>(refresh) : kSmoothFrameRate;
    const std::optional<int> asked = engine.getWindow().getFrameRate();
    return 1.0 / std::min(shown, asked ? static_cast<double>(*asked) : kSmoothFrameRate);
}

math::Vec2 Graphics3DPlugin::getViewSize(core::Engine& engine, const Camera3D& camera, const math::Rect2D& destination) {
    const math::Vec2 pixels = camera.getViewArea(destination).getSize() * engine.getService<graphics::Viewport>().getPixelsPerUnit();
    return pixels / engine.getWindow().getPixelDensity();
}

// The debug drawings fill the views that the app drew before the captures add views of their own, and post the labels of the views on the screen before the debug plugin draws them. A frame whose views or captures wait for the shader packages of 3D shows without them, and a frame whose environment waits for the light of its first bake shows it without its ambient light, so either is incomplete and the splash screen stays.
void Graphics3DPlugin::renderOverlay(core::Engine& engine, const core::Plugin::StageContext&) {
    if (engine.isDrawing()) {
        for (const std::weak_ptr<ModelAtlas3D>& held : modelAtlases) {
            if (const std::shared_ptr<ModelAtlas3D> atlas = held.lock()) {
                atlas->draw();
            }
        }
    }

    renderer.drawDebug(worldInspector ? Renderer3D::DebugDrawer([this](DebugDraw3D& draw) { worldInspector->mark(draw); }) : nullptr);
    appShown = appShown || engine.isFrameComplete();
    renderer.drawCaptures(appShown);
    if (engine.isDrawing()) {
        visibility->endViews();
    }

    if (panels && engine.isDrawing()) {
        if (!panels->endViews()) {
            engine.getFrames().markIncomplete();
        }
    }

    if (renderer.isReadingShaders() || renderer.isBakingEnvironments()) {
        engine.getFrames().markIncomplete();
    }
}

// A frame shows a pipeline that still compiles by leaving out what it draws, a view whose shaders still arrive by leaving out the view and a point cloud whose first points still load by leaving out the cloud, so each of them is incomplete.
void Graphics3DPlugin::finishFrame(core::Engine& engine, const core::Plugin::StageContext& stage) {
    if (!stage.drawing) {
        return;
    }

    waters->endFrame();
    if (renderer.isCompilingPipelines() || renderer.isReadingShaders() || renderer.isAwaitingProbes() || waters->isWaiting() || cloudKit->isWaiting()) {
        engine.getFrames().markIncomplete();
    }
}

// The lines that code keeps on the views and the reflection probes that capture by an interval take their time in every frame, also in those that an app that redraws on change skips, and ask for a frame alone once a line ends or a probe in sight captures.
void Graphics3DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (indexHold && !shaders->isWaitingForIndex()) {
        indexHold.reset();
    }

    const bool settled = panels && panels->settle();
    const double time = engine.getFrames().getTime();
    const double elapsed = time - std::exchange(linesTime, time);
    const bool ended = renderer.getDebugDraw().advance(static_cast<float>(elapsed));
    renderer.advanceProbes(elapsed);
    const bool drifted = volumeKit->takeDrift();
    const bool pointsArrived = cloudKit->settle();
    if (settled || ended || drifted || pointsArrived || isMoving() || visibility->hasNews()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Graphics3DPlugin::isMoving() const {
    // clang-format off
    const bool draws = std::ranges::any_of(modelAtlases, [](const std::weak_ptr<ModelAtlas3D>& held) {
        const std::shared_ptr<ModelAtlas3D> atlas = held.lock();
        return atlas && atlas->isDrawing();
    });
    // clang-format on
    return draws || (renderer.isRunning() && (renderer.isSettling() || renderer.isCapturing() || renderer.isChangingQuality() || renderer.isReadingShaders() || renderer.isAwaitingDraws() || renderer.isBakingEnvironments() || renderer.isCapturingProbes() || renderer.isBakingImpostors() || renderer.isBakingLightmaps() || waters->isWaiting()));
}

Camera3D Graphics3DPlugin::makeCamera() const {
    Camera3D made = settings.camera;
    if (renderer.isRunning()) {
        renderer.getQuality().applyTo(made);
    }

    return made;
}

const Shaders3D& Graphics3DPlugin::getShaders() const {
    checkRunning();
    return *shaders;
}

void Graphics3DPlugin::checkRunning() const {
    if (!shaders) {
        throw std::logic_error("The 3D graphics run only between the start and the stop of their plugin.");
    }
}

void Graphics3DPlugin::runBehaviors(core::Engine&, const core::Plugin::StageContext&) {
    behavior->runGraphs();
}

void Graphics3DPlugin::moveSounds(core::Engine&, const core::Plugin::StageContext&) {
    media->voices.update();
}

void Graphics3DPlugin::syncMeshes(core::Engine&, const core::Plugin::StageContext&) {
    renderer.takeQuality();
    for (const std::weak_ptr<ModelAtlas3D>& held : modelAtlases) {
        if (const std::shared_ptr<ModelAtlas3D> atlas = held.lock()) {
            atlas->prepare();
        }
    }

    mesh->sync();
}

std::shared_ptr<RenderWorld3D> Graphics3DPlugin::getRenderWorld(nodes::World& world) {
    if (std::shared_ptr<RenderWorld3D> found = findRenderWorld(world)) {
        return found;
    }

    const std::shared_ptr<nodes3d::NodeTree3D> tree = world.getTree<nodes3d::NodeTree3D>();
    auto made = std::make_shared<RenderWorld3D>();
    world.setPart(kWorldPart, std::make_unique<RenderWorldPart3D>(made, *tree));
    mesh->attach(tree, made);
    return made;
}

std::shared_ptr<RenderWorld3D> Graphics3DPlugin::findRenderWorld(const nodes::World& world) const {
    const auto* part = static_cast<const RenderWorldPart3D*>(world.findPart(kWorldPart));
    return part != nullptr ? part->getWorld() : nullptr;
}

std::shared_ptr<RenderWorld3D> Graphics3DPlugin::findTreeWorld(const nodes3d::NodeTree3D& tree) const {
    return mesh->find(tree);
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getMeshType() const noexcept {
    return mesh;
}

void Graphics3DPlugin::setMesh(const nodes::Component& component, Mesh3D value, std::vector<Material3D> materials) const {
    checkMeshComponent(component);
    MeshComponent3D::setMesh(component, std::move(value), std::move(materials));
}

void Graphics3DPlugin::setSplats(const nodes::Component& component, Splats3D splats) const {
    checkMeshComponent(component);
    MeshComponent3D::setSplats(component, std::move(splats));
}

const std::optional<Splats3D>& Graphics3DPlugin::getSplats(const nodes::Component& component) const {
    checkMeshComponent(component);
    return MeshComponent3D::getSplats(component);
}

void Graphics3DPlugin::setMorphWeights(const nodes::Component& component, std::span<const float> weights) const {
    checkMeshComponent(component);
    MeshComponent3D::setMorphWeights(component, weights);
}

std::optional<MeshInstance3D> Graphics3DPlugin::getInstance(const nodes::Component& component) const {
    checkMeshComponent(component);
    return MeshComponent3D::getEntry(component).instance;
}

std::span<const float> Graphics3DPlugin::getMorphWeights(const nodes::Component& component) const {
    checkMeshComponent(component);
    return MeshComponent3D::getMorphWeights(component);
}

void Graphics3DPlugin::setAttributes(const nodes::Component& component, std::vector<math::Vec4> attributes) const {
    checkMeshComponent(component);
    MeshComponent3D::setAttributes(component, std::move(attributes));
}

std::span<const math::Vec4> Graphics3DPlugin::getAttributes(const nodes::Component& component) const {
    checkMeshComponent(component);
    return MeshComponent3D::getAttributes(component);
}

void Graphics3DPlugin::setBatch(const nodes::Component& component, Copies3D batch) const {
    checkMeshComponent(component);
    MeshComponent3D::setCopies(component, std::move(batch));
}

void Graphics3DPlugin::setBatch(const nodes::Component& component, std::span<const float> matrices, const Copies3D::Floats& floats) const {
    checkMeshComponent(component);
    Copies3D batch;
    batch.read(matrices, floats);
    MeshComponent3D::setCopies(component, std::move(batch));
}

void Graphics3DPlugin::clearBatch(const nodes::Component& component) const {
    checkMeshComponent(component);
    MeshComponent3D::setCopies(component, std::nullopt);
}

bool Graphics3DPlugin::isBatched(const nodes::Component& component) const {
    checkMeshComponent(component);
    return MeshComponent3D::getCopies(component).has_value();
}

std::span<const math::Mat4> Graphics3DPlugin::getBatch(const nodes::Component& component) const {
    checkMeshComponent(component);
    const std::optional<Copies3D>& batch = MeshComponent3D::getCopies(component);
    return batch ? std::span<const math::Mat4>(batch->transforms) : std::span<const math::Mat4>();
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getLodGroupType() const noexcept {
    return lodGroups;
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getClipGroupType() const noexcept {
    return clipGroups;
}

void Graphics3DPlugin::setClipCap(const nodes::Component& component, const std::optional<Material3D>& material) const {
    if (component.getType() != clipGroups) {
        throw std::invalid_argument("The cap of a clip group needs a component of the type \"clipGroup3d\".");
    }

    ClipGroupComponent3D::setCap(component, material);
}

ClipGroup3D Graphics3DPlugin::findClipGroup(const nodes3d::Node3D& node) const {
    return mesh->findClipGroup(node);
}

void Graphics3DPlugin::checkMeshComponent(const nodes::Component& component) const {
    if (component.getType() != mesh) {
        throw std::invalid_argument("A mesh of a node needs a component of the type \"mesh3d\".");
    }
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getEnvironmentType() const noexcept {
    return environment;
}

void Graphics3DPlugin::setEnvironment(const nodes::Component& component, std::optional<lighting3d::Environment3D> value) const {
    checkEnvironmentComponent(component);
    EnvironmentComponent3D::setEnvironment(component, std::move(value));
}

std::optional<lighting3d::Environment3D> Graphics3DPlugin::getEnvironment(const nodes::Component& component) const {
    checkEnvironmentComponent(component);
    return EnvironmentComponent3D::getEnvironment(component);
}

void Graphics3DPlugin::checkEnvironmentComponent(const nodes::Component& component) const {
    if (component.getType() != environment) {
        throw std::invalid_argument("An environment of a node needs a component of the type \"environment3d\".");
    }
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getLightType() const noexcept {
    return light;
}

void Graphics3DPlugin::setLight(const nodes::Component& component, const lighting3d::Light3D& value) const {
    checkLightComponent(component);
    LightComponent3D::setLight(component, value);
}

lighting3d::Light3D Graphics3DPlugin::getLight(const nodes::Component& component) const {
    checkLightComponent(component);
    return LightComponent3D::getLight(component);
}

std::optional<LightInstance3D> Graphics3DPlugin::getLightInstance(const nodes::Component& component) const {
    checkLightComponent(component);
    return LightComponent3D::getInstance(component);
}

void Graphics3DPlugin::checkLightComponent(const nodes::Component& component) const {
    if (component.getType() != light) {
        throw std::invalid_argument("A light of a node needs a component of the type \"light3d\".");
    }
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getDecalType() const noexcept {
    return decal;
}

void Graphics3DPlugin::setDecal(const nodes::Component& component, const RenderWorld3D::DecalOptions& value) const {
    checkDecalComponent(component);
    DecalComponent3D::setDecal(component, value);
}

RenderWorld3D::DecalOptions Graphics3DPlugin::getDecal(const nodes::Component& component) const {
    checkDecalComponent(component);
    return DecalComponent3D::getDecal(component);
}

void Graphics3DPlugin::checkDecalComponent(const nodes::Component& component) const {
    if (component.getType() != decal) {
        throw std::invalid_argument("A decal of a node needs a component of the type \"decal3d\".");
    }
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getReflectionProbeType() const noexcept {
    return reflectionProbe;
}

void Graphics3DPlugin::setReflectionProbe(const nodes::Component& component, const lighting3d::ReflectionProbe3D& value) const {
    checkReflectionProbeComponent(component);
    ReflectionProbeComponent3D::Pool::set(component, value);
}

lighting3d::ReflectionProbe3D Graphics3DPlugin::getReflectionProbe(const nodes::Component& component) const {
    checkReflectionProbeComponent(component);
    return ReflectionProbeComponent3D::Pool::get(component);
}

void Graphics3DPlugin::refreshReflectionProbe(const nodes::Component& component) const {
    checkReflectionProbeComponent(component);
    ReflectionProbeComponent3D::Pool::refresh(component);
}

void Graphics3DPlugin::checkReflectionProbeComponent(const nodes::Component& component) const {
    if (component.getType() != reflectionProbe) {
        throw std::invalid_argument("A reflection probe of a node needs a component of the type \"reflectionProbe3d\".");
    }
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getTimeOfDayType() const noexcept {
    return timeOfDay;
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getLightProbeGridType() const noexcept {
    return lightProbeGrid;
}

void Graphics3DPlugin::setLightProbeGrid(const nodes::Component& component, const lighting3d::LightProbeGrid3D& value) const {
    checkLightProbeGridComponent(component);
    LightProbeGridComponent3D::Pool::set(component, value);
}

lighting3d::LightProbeGrid3D Graphics3DPlugin::getLightProbeGrid(const nodes::Component& component) const {
    checkLightProbeGridComponent(component);
    return LightProbeGridComponent3D::Pool::get(component);
}

void Graphics3DPlugin::refreshLightProbeGrid(const nodes::Component& component) const {
    checkLightProbeGridComponent(component);
    LightProbeGridComponent3D::Pool::refresh(component);
}

void Graphics3DPlugin::checkLightProbeGridComponent(const nodes::Component& component) const {
    if (component.getType() != lightProbeGrid) {
        throw std::invalid_argument("A grid of light probes of a node needs a component of the type \"lightProbeGrid3d\".");
    }
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getFogVolumeType() const noexcept {
    return fogVolume;
}

void Graphics3DPlugin::setFogVolume(const nodes::Component& component, const lighting3d::FogVolume3D& value) const {
    checkFogVolumeComponent(component);
    FogVolumeComponent3D::Pool::set(component, value);
}

lighting3d::FogVolume3D Graphics3DPlugin::getFogVolume(const nodes::Component& component) const {
    checkFogVolumeComponent(component);
    return FogVolumeComponent3D::Pool::get(component);
}

void Graphics3DPlugin::checkFogVolumeComponent(const nodes::Component& component) const {
    if (component.getType() != fogVolume) {
        throw std::invalid_argument("A volume of fog of a node needs a component of the type \"fogVolume3d\".");
    }
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getCameraType() const noexcept {
    return camera;
}

void Graphics3DPlugin::setCamera(const nodes::Component& component, Camera3D value) const {
    checkCameraComponent(component);
    CameraComponent3D::setCamera(component, std::move(value));
}

Camera3D Graphics3DPlugin::getCamera(const nodes::Component& component) const {
    checkCameraComponent(component);
    return CameraComponent3D::getCamera(component);
}

void Graphics3DPlugin::checkCameraComponent(const nodes::Component& component) const {
    if (component.getType() != camera) {
        throw std::invalid_argument("A camera of a node needs a component of the type \"camera3d\".");
    }
}

std::shared_ptr<Sprite3D> Graphics3DPlugin::createSprite(Sprite3D::Options options) const {
    checkRunning();
    return std::make_shared<Sprite3D>(billboards, std::move(options));
}

std::shared_ptr<Text3D> Graphics3DPlugin::createText(Text3D::Options options) const {
    checkRunning();
    if (fonts == nullptr) {
        throw std::logic_error("Text in the world needs the plugin \"haylen.text\". Take it out of \"engine.remove\" in \"haylen.json\" to use it.");
    }

    return std::make_shared<Text3D>(billboards, fonts->getDefaultFamily(), std::move(options));
}

std::shared_ptr<Lines3D> Graphics3DPlugin::createLines(Lines3D::Options options) const {
    checkRunning();
    return std::make_shared<Lines3D>(strokes, std::move(options));
}

std::shared_ptr<Points3D> Graphics3DPlugin::createPoints(Points3D::Options options) const {
    checkRunning();
    return std::make_shared<Points3D>(strokes, std::move(options));
}

std::shared_ptr<Water3D> Graphics3DPlugin::createWater(Water3D::Options options) const {
    checkRunning();
    return std::make_shared<Water3D>(waters, std::move(options));
}

std::shared_ptr<Volume3D> Graphics3DPlugin::createVolume(Volume3D::Options options) const {
    checkRunning();
    return std::make_shared<Volume3D>(volumeKit, std::move(options));
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getVolumeType() const noexcept {
    return volumes;
}

void Graphics3DPlugin::setVolumeData(const nodes::Component& component, std::shared_ptr<VolumeData3D> data) const {
    if (component.getType() != volumes) {
        throw std::invalid_argument("The volume of a node needs a component of the type \"volume3d\".");
    }

    VolumeComponent3D::setData(component, std::move(data));
}

std::shared_ptr<PointCloud3D> Graphics3DPlugin::createPointCloud(PointCloud3D::Options options) const {
    checkRunning();
    return std::make_shared<PointCloud3D>(cloudKit, std::move(options));
}

void Graphics3DPlugin::setMaxPoints(std::size_t value) {
    checkRunning();
    if (value < RenderSettings3D::kMinPointBudget || value > RenderSettings3D::kMaxPointBudget) {
        throw std::invalid_argument(std::format("The most points that the point clouds draw must be from {} to {}.", RenderSettings3D::kMinPointBudget, RenderSettings3D::kMaxPointBudget));
    }

    cloudKit->setMaxPoints(value);
}

std::size_t Graphics3DPlugin::getMaxPoints() const {
    checkRunning();
    return cloudKit->getMaxPoints();
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getLinesType() const noexcept {
    return lines;
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getPointsType() const noexcept {
    return points;
}

void Graphics3DPlugin::setLineData(const nodes::Component& component, std::shared_ptr<const LineData3D> data) const {
    if (component.getType() != lines) {
        throw std::invalid_argument("The lines of a node need a component of the type \"lines3d\".");
    }

    LineComponent3D::setData(component, std::move(data));
}

void Graphics3DPlugin::setPointData(const nodes::Component& component, std::shared_ptr<const PointData3D> data) const {
    if (component.getType() != points) {
        throw std::invalid_argument("The points of a node need a component of the type \"points3d\".");
    }

    PointComponent3D::setData(component, std::move(data));
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getPointCloudType() const noexcept {
    return pointClouds;
}

void Graphics3DPlugin::setPointCloudData(const nodes::Component& component, std::shared_ptr<const PointCloudData3D> data) const {
    if (component.getType() != pointClouds) {
        throw std::invalid_argument("The point cloud of a node needs a component of the type \"pointCloud3d\".");
    }

    PointCloudComponent3D::setData(component, std::move(data));
}

std::shared_ptr<GuiPanel3D> Graphics3DPlugin::createGuiPanel(const GuiPanel3D::Options& options, core::Lifetime owner) const {
    checkRunning();
    if (!panels) {
        throw std::logic_error("A panel of GUIs in the world needs the plugin \"haylen.ui\". Take it out of \"engine.remove\" in \"haylen.json\" to use it.");
    }

    return std::make_shared<GuiPanel3D>(panels, options, std::move(owner));
}

std::shared_ptr<Captions3D> Graphics3DPlugin::createCaptions(const Captions3D::Options& options, core::Lifetime owner) const {
    checkRunning();
    if (!panels) {
        throw std::logic_error("The captions of a world need the plugin \"haylen.ui\". Take it out of \"engine.remove\" in \"haylen.json\" to use them.");
    }

    return std::make_shared<Captions3D>(panels, options, std::move(owner));
}

std::shared_ptr<ModelAtlas3D> Graphics3DPlugin::createModelAtlas(core::Engine& engine, ModelAtlas3D::Options options, const core::Lifetime& owner) {
    checkRunning();
    std::erase_if(modelAtlases, [](const std::weak_ptr<ModelAtlas3D>& atlas) { return atlas.expired(); });
    auto made = std::make_shared<ModelAtlas3D>(engine, *this, std::move(options), owner);
    modelAtlases.push_back(made);
    return made;
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getGuiPanelType() const noexcept {
    return guiPanels;
}

std::shared_ptr<GuiPanel3D> Graphics3DPlugin::getGuiPanel(const nodes::Component& component) const {
    if (!guiPanels || component.getType() != guiPanels) {
        throw std::invalid_argument("The component is no \"guiPanel3d\" component.");
    }

    return GuiPanelComponent3D::getPanel(component);
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getSpriteType() const noexcept {
    return sprites;
}

void Graphics3DPlugin::setTexture(const nodes::Component& component, const graphics::Texture& texture) const {
    if (component.getType() == points) {
        PointComponent3D::setTexture(component, texture);
        return;
    }

    if (component.getType() != sprites) {
        throw std::invalid_argument("A texture of a node needs a component of the type \"sprite3d\" or \"points3d\".");
    }

    SpriteComponent3D::setTexture(component, texture);
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getTextType() const noexcept {
    return texts;
}

void Graphics3DPlugin::setFont(const nodes::Component& component, std::shared_ptr<text::FontFamily> family) const {
    if (!texts || component.getType() != texts) {
        throw std::invalid_argument("A font of a node needs a component of the type \"text3d\".");
    }

    TextComponent3D::setFont(component, std::move(family));
}

std::optional<nodes3d::Node3D> Graphics3DPlugin::findNode(const RenderWorld3D& world, MeshInstance3D instance) const {
    return mesh ? mesh->findNode(world, instance) : std::nullopt;
}

std::optional<math::Box3D> Graphics3DPlugin::getBounds(const nodes3d::Node3D& node) const {
    checkRunning();
    return mesh->measure(node);
}

void Graphics3DPlugin::setOutline(const nodes3d::Node3D& node, const std::optional<RenderWorld3D::Outline>& outline) const {
    checkRunning();
    mesh->setOutline(node, outline);
}

std::optional<RenderWorld3D::Outline> Graphics3DPlugin::getOutline(const nodes3d::Node3D& node) const {
    checkRunning();
    return mesh->getOutline(node);
}

// Most rays meet a node of the tree first, so only a ray that meets something else first asks for what lies behind it.
std::optional<Graphics3DPlugin::NodeHit> Graphics3DPlugin::raycast(const nodes3d::NodeTree3D& tree, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) {
    checkRunning();
    const std::shared_ptr<RenderWorld3D> world = mesh->find(tree);
    const std::optional<RenderWorld3D::Hit> nearest = world ? world->raycast(ray, options) : std::nullopt;
    if (!nearest) {
        return std::nullopt;
    }

    if (const std::optional<nodes3d::Node3D> node = findNode(*world, nearest->instance); node && &node->getTree() == &tree) {
        return NodeHit{.node = *node, .hit = *nearest};
    }

    hits.clear();
    world->raycastAll(ray, hits, options);
    for (const RenderWorld3D::Hit& hit : hits) {
        if (const std::optional<nodes3d::Node3D> node = findNode(*world, hit.instance); node && &node->getTree() == &tree) {
            return NodeHit{.node = *node, .hit = hit};
        }
    }

    return std::nullopt;
}

std::optional<Graphics3DPlugin::NodeHit> Graphics3DPlugin::pick(core::Engine& engine, const nodes3d::NodeTree3D& tree, const Camera3D& viewer, math::Vec2 point, const math::Rect2D& destination, const PickOptions& options) {
    if (!viewer.getViewArea(destination).contains(point)) {
        return std::nullopt;
    }

    const ui::Ui* interface = options.throughUi ? nullptr : engine.findService<ui::Ui>();
    if (interface != nullptr && interface->isCovering(point)) {
        return std::nullopt;
    }

    return raycast(tree, viewer.getRay(point, destination), {.layers = options.layers.value_or(viewer.layers), .hidden = options.hidden, .camera = &viewer, .viewSize = getViewSize(engine, viewer, destination), .threshold = options.threshold, .screenThreshold = options.screenThreshold});
}

std::vector<nodes3d::Node3D> Graphics3DPlugin::pickRect(core::Engine& engine, const nodes3d::NodeTree3D& tree, const Camera3D& viewer, const math::Rect2D& rect, const math::Rect2D& destination, const PickOptions& options, bool whole) {
    checkRunning();
    const std::shared_ptr<RenderWorld3D> world = mesh->find(tree);
    const math::Rect2D part = viewer.getViewArea(destination).intersection(rect);
    if (!world || part.isEmpty()) {
        return {};
    }

    const RenderWorld3D::RaycastOptions reach{.layers = options.layers.value_or(viewer.layers), .hidden = options.hidden, .camera = &viewer, .viewSize = getViewSize(engine, viewer, destination)};
    const math::Frustum3D frustum = viewer.getFrustum(part, destination);
    std::unordered_set<std::uint64_t> passed;
    if (whole) {
        // A node that shows several things, such as a mesh and its label, lies inside only when the rectangle leaves none of them out.
        world->queryFrustum(frustum, reachedInstances, {.reach = reach, .whole = true, .inverted = true});
        takeReached(*world, tree, passed);
    }

    world->queryFrustum(frustum, reachedInstances, {.reach = reach, .whole = whole});
    return takeReached(*world, tree, passed);
}

std::vector<nodes3d::Node3D> Graphics3DPlugin::takeReached(const RenderWorld3D& world, const nodes3d::NodeTree3D& tree, std::unordered_set<std::uint64_t>& passed) const {
    std::vector<nodes3d::Node3D> nodes;
    for (const RenderWorld3D::Reached& reached : reachedInstances) {
        const std::optional<nodes3d::Node3D> node = findNode(world, reached.instance);
        if (node && &node->getTree() == &tree && passed.insert(node->getKey()).second) {
            nodes.push_back(*node);
        }
    }

    return nodes;
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getBehaviorType() const noexcept {
    return behavior;
}

std::shared_ptr<const nodes::ComponentType> Graphics3DPlugin::getPointerType() const noexcept {
    return nodePointers;
}

struct Graphics3DPlugin::Reached {
    nodes::Component component{};
    PickedNode picked{};
};

std::optional<Behavior3D> Graphics3DPlugin::findBehavior(const nodes3d::BehaviorPlayer3D& player) const {
    const auto* target = dynamic_cast<const ModelBehaviorTarget3D*>(&player.getTarget());
    if (target == nullptr || !target->getNodes().getRoot().isValid()) {
        return std::nullopt;
    }

    const nodes::Component component = target->getNodes().getRoot().findComponent(behavior);
    return component.isValid() ? std::optional<Behavior3D>(component) : std::nullopt;
}

std::optional<Graphics3DPlugin::PickedNode> Graphics3DPlugin::selectNode(const RenderWorld3D& world, const math::Ray3D& ray, std::int32_t controller, std::uint32_t layers) {
    const std::optional<Reached> reached = findReached(world, ray, layers, false);
    if (!reached || !Behavior3D(reached->component).select(reached->picked.node, {.controller = controller, .point = reached->picked.point, .origin = ray.origin})) {
        return std::nullopt;
    }

    return reached->picked;
}

std::optional<Graphics3DPlugin::PickedNode> Graphics3DPlugin::hoverNode(const RenderWorld3D& world, const std::optional<math::Ray3D>& ray, std::int32_t controller, std::uint32_t layers) {
    const std::optional<Reached> reached = ray ? findReached(world, *ray, layers, true) : std::nullopt;
    behavior->moveHover(controller, reached ? BehaviorComponent3D::find(reached->component) : nullptr);
    if (!reached || !Behavior3D(reached->component).hover(reached->picked.node, {.controller = controller})) {
        return std::nullopt;
    }

    return reached->picked;
}

// The extensions let a pointer reach a node that shows nothing, such as a button of the size of a finger around a small picture, while the copy itself shows. Whatever belongs to no graph covers what lies behind it only while it shows.
std::optional<Graphics3DPlugin::Reached> Graphics3DPlugin::findReached(const RenderWorld3D& world, const math::Ray3D& ray, std::uint32_t layers, bool hovering) {
    checkRunning();
    hits.clear();
    world.raycastAll(ray, hits, {.layers = layers, .hidden = true});
    const ModelNodes3D::Action action = hovering ? ModelNodes3D::Action::Hover : ModelNodes3D::Action::Select;
    for (const RenderWorld3D::Hit& hit : hits) {
        const std::optional<nodes3d::Node3D> node = findNode(world, hit.instance);
        const std::optional<BehaviorComponent3D::Owner> owner = node ? BehaviorComponent3D::findOwner(behavior, *node) : std::nullopt;
        if (!owner) {
            if (world.isShown(hit)) {
                return std::nullopt;
            }

            continue;
        }

        const nodes3d::Node3D& root = owner->behavior->node;
        if (root.isWorldVisible() && owner->behavior->target->getNodes().canReceive(owner->node, action)) {
            return Reached{.component = root.findComponent(behavior), .picked = {.root = root, .node = *node, .point = hit.point, .distance = hit.distance}};
        }
    }

    return std::nullopt;
}

} // namespace haylen::graphics3d
