#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "haylen/3d/graphics/Behavior3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/CameraControl3DClient.hpp"
#include "haylen/3d/graphics/CameraControls3DProvider.hpp"
#include "haylen/3d/graphics/Captions3D.hpp"
#include "haylen/3d/graphics/GuiPanel3D.hpp"
#include "haylen/3d/graphics/LineData3D.hpp"
#include "haylen/3d/graphics/Lines3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/ModelAtlas3D.hpp"
#include "haylen/3d/graphics/ModelExport3D.hpp"
#include "haylen/3d/graphics/PluginCameraControl3D.hpp"
#include "haylen/3d/graphics/PointCloud3D.hpp"
#include "haylen/3d/graphics/PointCloudData3D.hpp"
#include "haylen/3d/graphics/PointData3D.hpp"
#include "haylen/3d/graphics/Points3D.hpp"
#include "haylen/3d/graphics/RenderSettings3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/Splats3D.hpp"
#include "haylen/3d/graphics/Sprite3D.hpp"
#include "haylen/3d/graphics/SvgExport3D.hpp"
#include "haylen/3d/graphics/Text3D.hpp"
#include "haylen/3d/graphics/Volume3D.hpp"
#include "haylen/3d/graphics/VolumeData3D.hpp"
#include "haylen/3d/graphics/Water3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/FogVolume3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/3d/nodes/BehaviorOperations3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeProperties3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/text/FontFamily.hpp"

namespace haylen::graphics3d {
class BehaviorComponent3D;
class BillboardKit3D;
class CameraComponent3D;
class DecalComponent3D;
class EnvironmentComponent3D;
class FogVolumeComponent3D;
class GuiPanelComponent3D;
class GuiPanels3D;
class GuiPanels3DService;
class LightComponent3D;
class LightProbeGridComponent3D;
class LineComponent3D;
class ClipGroupComponent3D;
class LodGroupComponent3D;
class MeshComponent3D;
class PointCloudComponent3D;
class PointCloudKit3D;
class PointComponent3D;
class PointerComponent3D;
class ReflectionProbeComponent3D;
class SpriteComponent3D;
class StrokeKit3D;
class TextComponent3D;
class TimeOfDayComponent3D;
class VisibilityComponent3D;
class VolumeComponent3D;
class VolumeKit3D;
class WaterKit3D;
class WorldInspector3D;
class WorldPointers3D;
} // namespace haylen::graphics3d

namespace haylen::audio {
class Decoders;
}

namespace haylen::core {
template <typename Provider, typename Client> class NamedRegistry;
}

namespace haylen::gltf {
class GltfExtensions3D;
}

namespace haylen::graphics {
class Video;
}

namespace haylen::nodes {
class Component;
class ComponentType;
class NodesPlugin;
class NodeTree;
class World;
} // namespace haylen::nodes

namespace haylen::nodes3d {
class BehaviorPlayer3D;
class NodeTree3D;
} // namespace haylen::nodes3d

namespace haylen::text {
class FontLibrary;
}

namespace haylen::graphics3d {

class Antialiasings3DService;
class BehaviorOperations3DService;
class Cameras3DService;
class DebugDraw3D;
class Materials3DService;
class MaterialTrack3D;
class LightProbes3DService;
class LightProfiles3DService;
class Meshes3DService;
class ModelCopies3D;
class ModelPrefabs3D;
class Models3DService;
class ModelSounds3D;
struct ModelMedia3D;
class Parameters3DService;
class Passes3DService;
class PostEffects3DService;
class RenderWorlds3DService;
class SoundTrack3D;
class ToneMappings3DService;
class VideoTrack3D;
class ViewEffects3DService;
class PickSources3DService;
class Views3DService;

// Owns the 3D renderer of the engine and the shader packages of 3D that the app declares the features of in the `graphics3d` section of `haylen.json`, which it reads before any Lua runs with the camera that the cameras of the app start from, and provides the renderer as the source-only service `haylen.graphics3d.Renderer3D`, which C++ code and plugins find with `engine.getService<graphics3d::Renderer3D>()`, adds it to the frame composer as a source of the frame, so the views of 3D take their places among the canvases of 2D, offers the scene transitions of 3D to the scene manager by their names, and provides `haylen.graphics3d.Meshes3D`, `haylen.graphics3d.Models3D`, `haylen.graphics3d.RenderWorlds3D`, `haylen.graphics3d.Cameras3D`, `haylen.graphics3d.Views3D`, `haylen.graphics3d.Materials3D`, `haylen.graphics3d.Parameters3D`, `haylen.graphics3d.Passes3D`, `haylen.graphics3d.PostEffects3D`, `haylen.graphics3d.ToneMappings3D`, `haylen.graphics3d.Antialiasings3D`, `haylen.graphics3d.ViewEffects3D`, `haylen.graphics3d.PickSources3D` and `haylen.graphics3d.BehaviorOperations3D`, through which plugins of every language make meshes, models and render worlds and draw them, and add materials, parameters that materials share, passes, effects of the post chain, tone mappings, antialiasing methods, effects of the screen and sources of picks to the renderer and operations to the behavior graphs of models. It keeps the render world of each `nodes::World` that asks for one, registers the `mesh3d` component type of 3D nodes, whose instances show in the render world of the world of their tree, the `light3d` component type, whose lights shine in that render world, the `camera3d` component type, whose cameras ride on their nodes, and the `sprite3d`, `text3d`, `guiPanel3d`, `lines3d` and `points3d` component types, whose sprites, texts, panels of GUIs, lines and points show in that render world, the `environment3d` component type, whose environment surrounds that render world, the `pointer3d` component type, whose nodes hear the pointers over what they show, and the `visibility3d` component type, whose nodes tell when they come on the screen and leave it, and loads the glTF files of the package as the asset type `model3d`, whose models it places in trees of 3D nodes and shows in the model views of the UI, the kind `modelView3d`, which file previews show the files of that type with.
class Graphics3DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.graphics3d.Graphics3D";
    static constexpr std::string_view kSection = "graphics3d";

    Graphics3DPlugin();
    ~Graphics3DPlugin() override;

    Graphics3DPlugin(const Graphics3DPlugin&) = delete;
    Graphics3DPlugin& operator=(const Graphics3DPlugin&) = delete;

    // The key of the part of a `nodes::World` that holds its render world.
    static constexpr std::string_view kWorldPart = "haylen.graphics3d";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // The captures of the renderer draw their next frame once the app drew, over everything else of the frame, and a frame whose views or captures waited for the shader packages of 3D is incomplete.
    void renderOverlay(core::Engine& engine, const core::Plugin::StageContext& context);

    // A frame whose views skipped draws while their pipelines compiled is incomplete, which the frame learns only as it submits.
    void finishFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    // Throws `std::logic_error` before the plugin starts and after it stops.
    [[nodiscard]] const Shaders3D& getShaders() const;

    // The settings of the `graphics3d` section of `haylen.json`, which the app started with.
    [[nodiscard]] const RenderSettings3D& getSettings() const noexcept {
        return settings;
    }

    // The camera that every camera of `graphics3d.newCamera` starts from: the one of the settings, with the antialiasing, the samples and the resolution scale of the quality that the renderer has now.
    [[nodiscard]] Camera3D makeCamera() const;

    // The most lights that one view takes, from the key `lights` of the `graphics3d` section of `haylen.json`.
    [[nodiscard]] std::uint32_t getLightBudget() const noexcept {
        return settings.lights;
    }

    // Places the instances of the `mesh3d` components of every tree before the frame draws, which costs as much as the nodes that moved.
    void syncMeshes(core::Engine& engine, const core::Plugin::StageContext& context);

    // The render world of a world of nodes, which the plugin makes the first time it is asked for. The 3D tree of the world takes it, so the meshes of the tree show in it, and it ends with the world. Throws `std::logic_error` for a destroyed world.
    [[nodiscard]] std::shared_ptr<RenderWorld3D> getRenderWorld(nodes::World& world);

    // The render world of a world of nodes, or null before something asked for it.
    [[nodiscard]] std::shared_ptr<RenderWorld3D> findRenderWorld(const nodes::World& world) const;

    // The render world of the world of the tree while both live, or null.
    [[nodiscard]] std::shared_ptr<RenderWorld3D> findTreeWorld(const nodes3d::NodeTree3D& tree) const;

    // The `mesh3d` component type, and the mesh and materials that a component of it shows from the next frame. Throws `std::invalid_argument` for a component of another type, an invalid mesh, no material or an invalid material, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getMeshType() const noexcept;
    void setMesh(const nodes::Component& component, Mesh3D mesh, std::vector<Material3D> materials) const;

    // The instance of the render world of its tree that a `mesh3d` component shows its mesh as, for what works on instances, such as the bake of a lightmap, or nothing without a mesh and before the first frame after it got one. Throws `std::invalid_argument` for a component of another type, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::optional<MeshInstance3D> getInstance(const nodes::Component& component) const;

    // The box in the world that holds the meshes and the clouds of splats at a node and below it, such as a model that a camera frames, or nothing without one. A skinned or morphed mesh, a cloud and a batch of copies count with the sphere around them as of the last frame. Throws `std::invalid_argument` for a node that is gone.
    [[nodiscard]] std::optional<math::Box3D> getBounds(const nodes3d::Node3D& node) const;

    // The outline around every mesh that the components at a node and below it show now, as `RenderWorld3D::setOutline` draws it around an instance, such as the mark of a model that a person picked, or none, and the outline of the mesh nearest to the node that draws one. Clouds of splats draw none, since they cover no surface whose edge an outline follows. Throws `std::invalid_argument` for a node that is gone and for the values that `RenderWorld3D::setOutline` refuses.
    void setOutline(const nodes3d::Node3D& node, const std::optional<RenderWorld3D::Outline>& outline) const;
    [[nodiscard]] std::optional<RenderWorld3D::Outline> getOutline(const nodes3d::Node3D& node) const;

    // The `lodGroup3d` component type, a group of levels of detail of the meshes at its node and below it, each at the level that the `lodGroupLevel` of its component names.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getLodGroupType() const noexcept;

    // The `clipGroup3d` component type, a clip group of everything that shows at its node and below it, whose planes lie in the space of the node, and the material made in code that closes the cuts of a component of it, or none, which saving the node leaves out. Throws `std::invalid_argument` for a component of another type and a material that `Material3D::checkClipCap` refuses, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getClipGroupType() const noexcept;
    void setClipCap(const nodes::Component& component, const std::optional<Material3D>& material) const;

    // The clip group of the nearest `clipGroup3d` component at the node or above it, in the render world of its tree, or no valid group, such as for a part of the world that follows a node without being a component of it.
    [[nodiscard]] ClipGroup3D findClipGroup(const nodes3d::Node3D& node) const;

    // The cloud of gaussian splats that a mesh component draws from the next frame in place of a mesh, as `RenderWorld3D::setSplats` draws it, or none. Throws `std::invalid_argument` for a component of another type, an invalid cloud and a component with copies.
    void setSplats(const nodes::Component& component, Splats3D splats) const;
    [[nodiscard]] const std::optional<Splats3D>& getSplats(const nodes::Component& component) const;

    // The weights of the morph targets that a mesh component starts from, which the tracks of weights of the animator above it replace while they play, or none, which leaves every weight at 0. Throws `std::invalid_argument` for a component of another type, weights of a mesh without morph targets, another count of weights than the targets of its mesh and weights that are not finite.
    void setMorphWeights(const nodes::Component& component, std::span<const float> weights) const;
    [[nodiscard]] std::span<const float> getMorphWeights(const nodes::Component& component) const;

    // The attributes that the surface shaders of a mesh component read with `haylen_instance_attribute`, as `RenderWorld3D::setAttributes` gives them to an instance. Throws `std::invalid_argument` for a component of another type, and as `RenderWorld3D::setAttributes` does.
    void setAttributes(const nodes::Component& component, std::vector<math::Vec4> attributes) const;
    [[nodiscard]] std::span<const math::Vec4> getAttributes(const nodes::Component& component) const;

    // Draws the mesh of a mesh component once for each copy, as `RenderWorld3D::setBatch` draws an instance, with each matrix in the space of its node, until `clearBatch` draws it once at its node again. The copies of a glTF file of `EXT_mesh_gpu_instancing` come this way. The float form reads the copies as `Copies3D::read` does. Throws `std::invalid_argument` for a component of another type, and as `RenderWorld3D::setBatch` does.
    void setBatch(const nodes::Component& component, Copies3D batch) const;
    void setBatch(const nodes::Component& component, std::span<const float> matrices, const Copies3D::Floats& floats = {}) const;
    void clearBatch(const nodes::Component& component) const;
    [[nodiscard]] bool isBatched(const nodes::Component& component) const;

    // The matrices of the copies of a batched mesh component, or none for one without a batch.
    [[nodiscard]] std::span<const math::Mat4> getBatch(const nodes::Component& component) const;

    // The `environment3d` component type, and the environment that a component of it gives the render world of its tree, or none. Throws `std::invalid_argument` for a component of another type, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getEnvironmentType() const noexcept;
    void setEnvironment(const nodes::Component& component, std::optional<lighting3d::Environment3D> environment) const;
    [[nodiscard]] std::optional<lighting3d::Environment3D> getEnvironment(const nodes::Component& component) const;

    // The `light3d` component type, and the light that a component of it shines in the render world of its tree at the world transform of its node, along the negative z axis of the node. Throws `std::invalid_argument` for a component of another type and with the errors of `RenderWorld3D::addLight`, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getLightType() const noexcept;
    void setLight(const nodes::Component& component, const lighting3d::Light3D& light) const;
    [[nodiscard]] lighting3d::Light3D getLight(const nodes::Component& component) const;

    // The light of the render world of its tree that a `light3d` component shines as, or nothing while no light shines, with the errors of `getLight`.
    [[nodiscard]] std::optional<LightInstance3D> getLightInstance(const nodes::Component& component) const;

    // The `decal3d` component type, and the decal that a component of it lays in the render world of its tree at the world transform of its node, whose scale multiplies the size of the decal, along the negative z axis of the node. Throws `std::invalid_argument` for a component of another type and with the errors of `RenderWorld3D::addDecal`, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getDecalType() const noexcept;
    void setDecal(const nodes::Component& component, const RenderWorld3D::DecalOptions& decal) const;
    [[nodiscard]] RenderWorld3D::DecalOptions getDecal(const nodes::Component& component) const;

    // The `reflectionProbe3d` component type, and the reflection probe of a component of it in the render world of its tree, whose box lies around the node, turns with it and grows with its world scale. A refresh captures the world again. Each throws `std::invalid_argument` for a component of another type and with the errors of `RenderWorld3D::addReflectionProbe`, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getReflectionProbeType() const noexcept;
    void setReflectionProbe(const nodes::Component& component, const lighting3d::ReflectionProbe3D& probe) const;
    [[nodiscard]] lighting3d::ReflectionProbe3D getReflectionProbe(const nodes::Component& component) const;
    void refreshReflectionProbe(const nodes::Component& component) const;

    // The `timeOfDay3d` component type, which turns the sun, the moon and the stars of its world by the hour, the day and the latitude.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getTimeOfDayType() const noexcept;

    // The `lightProbeGrid3d` component type, and the grid of light probes of a component of it in the render world of its tree, whose box lies around the node, turns with it and grows with its world scale. A refresh captures the world again. Each throws `std::invalid_argument` for a component of another type and with the errors of `RenderWorld3D::addLightProbeGrid`, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getLightProbeGridType() const noexcept;
    void setLightProbeGrid(const nodes::Component& component, const lighting3d::LightProbeGrid3D& grid) const;
    [[nodiscard]] lighting3d::LightProbeGrid3D getLightProbeGrid(const nodes::Component& component) const;
    void refreshLightProbeGrid(const nodes::Component& component) const;

    // The `fogVolume3d` component type, and the volume of fog of a component of it in the render world of its tree, which lies around the node, turns with it and grows with its world scale. Each throws `std::invalid_argument` for a component of another type and with the errors of `RenderWorld3D::addFogVolume`, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getFogVolumeType() const noexcept;
    void setFogVolume(const nodes::Component& component, const lighting3d::FogVolume3D& volume) const;
    [[nodiscard]] lighting3d::FogVolume3D getFogVolume(const nodes::Component& component) const;

    // The `camera3d` component type, and the camera of a component of it, at the world position and rotation of its node, which a view draws with. A new component starts from the camera of `makeCamera`. Throws `std::invalid_argument` for a component of another type, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getCameraType() const noexcept;
    void setCamera(const nodes::Component& component, Camera3D camera) const;
    [[nodiscard]] Camera3D getCamera(const nodes::Component& component) const;

    // Makes a camera control of a kind that a plugin adds to `haylen.graphics3d.CameraControls3D`, by the name of the kind, with the settings of the app, a JSON object. Throws `core::ContractError` for a name that no kind holds and for settings that the kind refuses.
    [[nodiscard]] std::unique_ptr<PluginCameraControl3D> createCameraControl(std::string_view name, const Camera3D& from, const std::string& controlSettings = "{}") const;

    // Make a sprite and a text of the world, which show once `RenderWorld3D::addPart` adds them to a render world, and which draw no more once the plugin stops. Throw as the constructors of `Sprite3D` and `Text3D` do, `std::logic_error` before the plugin starts and after it stops, and, for a text, when the app leaves out the plugin `haylen.text`.
    [[nodiscard]] std::shared_ptr<Sprite3D> createSprite(Sprite3D::Options options) const;
    [[nodiscard]] std::shared_ptr<Text3D> createText(Text3D::Options options) const;

    // Make lines and points of the world, which show once `RenderWorld3D::addPart` adds them to a render world, and which draw no more once the plugin stops. Throw as the constructors of `Lines3D` and `Points3D` do, and `std::logic_error` before the plugin starts and after it stops.
    [[nodiscard]] std::shared_ptr<Lines3D> createLines(Lines3D::Options options) const;
    [[nodiscard]] std::shared_ptr<Points3D> createPoints(Points3D::Options options) const;

    // Makes the water that moves the surfaces of a material, once `RenderWorld3D::addPart` adds it to a render world, and which moves no more once the plugin stops. Throws as the constructor of `Water3D` does, and `std::logic_error` before the plugin starts and after it stops.
    [[nodiscard]] std::shared_ptr<Water3D> createWater(Water3D::Options options) const;

    // Makes a volume of values, which shows once `RenderWorld3D::addPart` adds it to a render world, and which draws no more once the plugin stops. Throws as the constructor of `Volume3D` does, and `std::logic_error` before the plugin starts and after it stops.
    [[nodiscard]] std::shared_ptr<Volume3D> createVolume(Volume3D::Options options) const;

    // The `volume3d` component type, and showing data in a component of it, which the components that show the same data share and which takes the place of the volume of its path, so saving leaves it out. Throws `std::invalid_argument` for a component of another type and as `Volume3D::setOptions` does, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getVolumeType() const noexcept;
    void setVolumeData(const nodes::Component& component, std::shared_ptr<VolumeData3D> data) const;

    // Makes a cloud of any number of points, which shows once `RenderWorld3D::addPart` adds it to a render world, and which draws no more once the plugin stops. Throws as the constructor of `PointCloud3D` does, and `std::logic_error` before the plugin starts and after it stops.
    [[nodiscard]] std::shared_ptr<PointCloud3D> createPointCloud(PointCloud3D::Options options) const;

    // The most points that every point cloud of the app draws together, which starts from the `graphics3d.maxPoints` of `haylen.json`. Throw `std::invalid_argument` for a count outside `RenderSettings3D::kMinPointBudget` to `kMaxPointBudget` and `std::logic_error` before the plugin starts and after it stops.
    void setMaxPoints(std::size_t value);
    [[nodiscard]] std::size_t getMaxPoints() const;

    // The `pointCloud3d` component type, and showing data in a component of it, which the components that show the same data share and which saving leaves out. Throws `std::invalid_argument` for a component of another type, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getPointCloudType() const noexcept;
    void setPointCloudData(const nodes::Component& component, std::shared_ptr<const PointCloudData3D> data) const;

    // The `lines3d` and `points3d` component types, and showing data in a component of them, which the components that show the same data share and which takes the place of the points of its values, so saving leaves it out. Throw `std::invalid_argument` for a component of another type and for data that `validate` of the data refuses, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getLinesType() const noexcept;
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getPointsType() const noexcept;
    void setLineData(const nodes::Component& component, std::shared_ptr<const LineData3D> data) const;
    void setPointData(const nodes::Component& component, std::shared_ptr<const PointData3D> data) const;

    // The `sprite3d` component type, and showing a texture in a component of it or of the type `points3d`, which saving names by the package path it loaded from. Throws `std::invalid_argument` for a component of another type, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getSpriteType() const noexcept;
    void setTexture(const nodes::Component& component, const graphics::Texture& texture) const;

    // The `text3d` component type, null in an app that leaves out the plugin `haylen.text`, and drawing a component of it in a family made in code, which saving leaves out. Throws `std::invalid_argument` for a component of another type or no family, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getTextType() const noexcept;
    void setFamily(const nodes::Component& component, std::shared_ptr<text::FontFamily> family) const;

    // Makes a panel of the world that shows GUIs, whose surface ends with the owner, and which shows once `RenderWorld3D::addPart` adds it to a render world. Throws as the constructor of `GuiPanel3D` does, and `std::logic_error` when the app leaves out the plugin `haylen.ui`.
    [[nodiscard]] std::shared_ptr<GuiPanel3D> createGuiPanel(const GuiPanel3D::Options& options, core::Lifetime owner = {}) const;

    // Makes the captions of a world, which end with the owner and show once `RenderWorld3D::addPart` adds them to a render world. Throws as the constructor of `Captions3D` does, and `std::logic_error` when the app leaves out the plugin `haylen.ui`.
    [[nodiscard]] std::shared_ptr<Captions3D> createCaptions(const Captions3D::Options& options, core::Lifetime owner = {}) const;

    // Makes an atlas that draws models of 3D as pictures for sprites, which ends with the owner and with the plugin. Throws `std::invalid_argument` for options that `ModelAtlas3D::Options::check` refuses, and `std::logic_error` when the plugin is not running.
    [[nodiscard]] std::shared_ptr<ModelAtlas3D> createModelAtlas(core::Engine& engine, ModelAtlas3D::Options options, const core::Lifetime& owner = {});

    // The `guiPanel3d` component type, null in an app that leaves out the plugin `haylen.ui`, and the panel of a component of it, whose surface the GUIs mount on. Throws `std::invalid_argument` for a component of another type, and as `nodes::Component` does once its node is gone.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getGuiPanelType() const noexcept;
    [[nodiscard]] std::shared_ptr<GuiPanel3D> getGuiPanel(const nodes::Component& component) const;

    // Places a model in a tree under a root node of the properties, a child of the parent or a root of the tree for an invalid parent, named after the file of the model when the properties name nothing, as `ModelInstancer3D` describes, and returns the root. Every instance shares the meshes, materials and clips of the model, and follows its file when hot reload reads it again, as `ModelCopies3D` describes. Throws `std::logic_error` for a model with a skeleton or animations when the app leaves out the plugin `haylen.animation3d`, and as `nodes3d::NodeTree3D::add` does, leaving the tree as it was.
    nodes3d::Node3D instantiate(const Model3D& model, nodes3d::NodeTree3D& tree, const nodes3d::Node3D& parent, nodes3d::NodeProperties3D properties);

    // Places one of the `Model3D::getScenes` of a model by its name in place of the scene that its file shows. Throws `std::invalid_argument` also for a scene that the file lacks.
    nodes3d::Node3D instantiate(const Model3D& model, nodes3d::NodeTree3D& tree, const nodes3d::Node3D& parent, nodes3d::NodeProperties3D properties, std::string_view scene);

    // Writes the nodes with everything below them into the bytes of a GLB file, as `docs/3d/models.md` describes, and hands them to the callback on the frame thread in a later frame, which a call whose owner ended never does. The file holds the nodes as they are in this frame, each of the given ones with the transform it has under its parent: their meshes with their levels, morph targets and skins, the copies of batches, the materials with their images and their baked light, the lights, the cameras, the light probes and the reflection probes that hold baked light and the clips of their animators, with the data of each node as its `extras`. It warns once of each kind of thing that glTF does not hold. Throws `std::invalid_argument` for no nodes, a node that is gone, invalid options and a mesh without its triangles in memory, which `Mesh3D` keeps with `keepData`.
    void encodeModel(core::Engine& engine, std::span<const nodes3d::Node3D> nodes, const ModelExport3D& options, ModelExport3D::Callback done, core::Lifetime owner = {});

    // Draws the world as the camera sees it now into the text of an SVG image, as `docs/3d/rendering.md` describes, and hands it to the callback on the frame thread in a later frame, which a call whose owner ended never does. The image holds the triangles of the meshes that the camera sees, in flat colors with their lines, and leaves out textures, shadows, sprites, texts and splats. Throws `std::invalid_argument` for invalid options, a stereo camera, a camera that cannot draw and a mesh without its triangles in memory, which `Mesh3D` keeps with `keepData`.
    void encodeSvg(core::Engine& engine, const RenderWorld3D& world, const Camera3D& viewer, const SvgExport3D& options, SvgExport3D::Callback done, core::Lifetime owner = {});

    // Shows a copy of a model that `instantiate` placed with the materials of one of its `Model3D::getMaterialVariants`, such as a color that a product comes in, or with the materials of the file for an empty name, while a material that the app gave a mesh of the copy stays, and the variant that the copy shows, empty for the materials of the file. The copy keeps its variant when hot reload reads the file again and the file still has it. Throws `std::invalid_argument` for a node that is no root of a copy of a model that lives and for a variant that the file lacks.
    void setMaterialVariant(const nodes3d::Node3D& root, std::string_view variant);
    [[nodiscard]] const std::string& getMaterialVariant(const nodes3d::Node3D& root) const;

    // The videos of `KHR_texture_video` that a copy of a model that `instantiate` placed plays in its materials, in the order of the textures of the file, which every copy of the model shares, so an app plays, pauses and seeks them and gives them their sound, which starts muted. Throws `std::invalid_argument` for a node that is no root of a copy of a model that lives.
    [[nodiscard]] std::vector<std::shared_ptr<graphics::Video>> getVideos(const nodes3d::Node3D& root) const;

    // The sounds of `KHR_audio_emitter` and `KHR_audio_graph` that a copy of a model that `instantiate` placed plays, each copy its own, which the app plays, pauses and stops by the names of their sources, or null for a copy of a model without sounds. Throws as `getVideos` does.
    [[nodiscard]] std::shared_ptr<ModelSounds3D> getSounds(const nodes3d::Node3D& root) const;

    // The `behavior3d` component type, which `Behavior3D` reads and controls and which `instantiate` adds to the root of every copy of a model with behavior graphs of `KHR_interactivity`, and the operations that the graphs run, which an app adds those of its own glTF extensions to before a graph that runs them starts.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getBehaviorType() const noexcept;
    [[nodiscard]] nodes3d::BehaviorOperations3D& getBehaviorOperations() noexcept {
        return behaviorOperations;
    }

    // The `pointer3d` component type, whose nodes hear the pointers that meet what they show, and which `Pointer3D` listens to.
    [[nodiscard]] std::shared_ptr<const nodes::ComponentType> getPointerType() const noexcept;

    // The behavior whose graph a player runs, which an operation of an app reaches the copy of the model with through the call that it gets, or none for a player that runs no copy.
    [[nodiscard]] std::optional<Behavior3D> findBehavior(const nodes3d::BehaviorPlayer3D& player) const;

    // A node of a copy of a model that a pointer reached, with the point of its mesh that the ray met in the world and how far that is.
    struct PickedNode {
        nodes3d::Node3D root{};
        nodes3d::Node3D node{};
        math::Vec3 point{};
        float distance = 0.0F;
    };

    // Hands the behavior graph of a copy of a model the press of a pointer, such as a click, a tap or the trigger of a hand of XR, on the node that a ray of the world meets first, and returns that node, or nothing when the ray meets none. A ray passes the nodes that the file or the graph made no target of selection, and stops at whatever else the world shows. The layers are those of the camera that the person looks through.
    std::optional<PickedNode> selectNode(const RenderWorld3D& world, const math::Ray3D& ray, std::int32_t controller = 0, std::uint32_t layers = 0xFFFFFFFFU);

    // Tells the behavior graphs which node a pointer is over by its ray, as `selectNode` finds it by the nodes that may be hovered, or that the pointer left them for no ray, such as a finger that lifted. An app calls it in every frame that the pointer is over the world, since the nodes and the camera move under a pointer that rests.
    std::optional<PickedNode> hoverNode(const RenderWorld3D& world, const std::optional<math::Ray3D>& ray, std::int32_t controller = 0, std::uint32_t layers = 0xFFFFFFFFU);

    // The node of 3D whose component shows as the instance of the world, a mesh, a sprite, a text, a panel, lines or points, or nothing when no node holds it, such as for the inspector of the debug tools, which edits a node that a pick of its instance selects.
    [[nodiscard]] std::optional<nodes3d::Node3D> findNode(const RenderWorld3D& world, MeshInstance3D instance) const;

    // A node of a tree that a ray met, with where the ray met what a component of it shows.
    struct NodeHit {
        nodes3d::Node3D node{};
        RenderWorld3D::Hit hit{};
    };

    // Which nodes a pick through a camera reaches: those of the layers, by default the layers of the camera, and, for a pick at a point, also behind the interface of the app where it asks for them and beside thin lines and small points by the thresholds of `RenderWorld3D::RaycastOptions`.
    struct PickOptions {
        std::optional<std::uint32_t> layers{};
        bool hidden = false;
        bool throughUi = false;
        float threshold = 0.0F;
        float screenThreshold = 0.0F;
    };

    // The node of the tree that a ray of its world meets first, or nothing. It asks what `RenderWorld3D::raycast` asks, the pickable meshes, sprites, texts, panels, lines and points where the last frame drew them, and passes what no node of the tree shows, such as an instance that the app added to the render world itself.
    [[nodiscard]] std::optional<NodeHit> raycast(const nodes3d::NodeTree3D& tree, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options);

    // The node of the tree that the person sees at a point of a destination through a camera, or nothing outside the part of the destination that the camera draws and where the interface of the app covers the point.
    [[nodiscard]] std::optional<NodeHit> pick(core::Engine& engine, const nodes3d::NodeTree3D& tree, const Camera3D& viewer, math::Vec2 point, const math::Rect2D& destination, const PickOptions& options);

    // The nodes of the tree that a rectangle of a destination reaches through a camera, each once, such as those that a person drags a rectangle around, or only those that lie in it with everything that they show and a ray could meet. A rectangle without area reaches none.
    [[nodiscard]] std::vector<nodes3d::Node3D> pickRect(core::Engine& engine, const nodes3d::NodeTree3D& tree, const Camera3D& viewer, const math::Rect2D& rect, const math::Rect2D& destination, const PickOptions& options, bool whole);

    // The size in points of the screen of the view that a camera draws into a destination in design units, such as the visible part of the screen, which the `viewSize` of `RenderWorld3D::RaycastOptions` takes.
    [[nodiscard]] static math::Vec2 getViewSize(core::Engine& engine, const Camera3D& camera, const math::Rect2D& destination);

    // Moves the sounds of the copies of models to their nodes once the nodes of the frame took their places.
    void moveSounds(core::Engine& engine, const core::Plugin::StageContext& context);

    // Runs the behavior graphs of the copies of models once every component of the frame updated, before the bones that they move take their pose.
    void runBehaviors(core::Engine& engine, const core::Plugin::StageContext& context);

    // Makes the model of the data that a worker read, on the frame thread, as `Model3D::create` does, and warns once of the primitives of points and lines and of the channels of animations that the model leaves out.
    [[nodiscard]] Model3D createModel(graphics::Device& device, const ModelData3D& data) const;

  private:
    // The seconds between two frames of the app.
    [[nodiscard]] static double getFrameInterval(core::Engine& engine);

    void offerTransitions(core::Engine& engine);

    // A model that a worker read and that the frame thread makes in steps.
    struct ModelLoad {
        std::shared_ptr<const ModelData3D> data;
        Model3D::Upload upload;
    };

    // The options that a load of a file of splats takes, which the file itself does not tell.
    struct SplatOptions {
        SplatData3D::ColorSpace colorSpace = SplatData3D::ColorSpace::Srgb;
        SplatData3D::Axes axes = SplatData3D::Axes::RightUpBack;
    };

    // The options that a load of a model takes, for an app that keeps the features. The barycentric coordinates split vertices, so an app that leaves the wireframes out keeps the meshes of its models as they are.
    [[nodiscard]] static ModelData3D::Options readModelOptions(const core::Json& options, const Features3D& features, const audio::Decoders* sounds = nullptr, core::JobSystem* jobs = nullptr);
    [[nodiscard]] static SplatOptions readSplatOptions(const core::Json& options);
    // Whether the options of a load stream the textures of the model, whose load then reads its file in ranges.
    [[nodiscard]] static bool readsInRanges(const core::Json& options);
    [[nodiscard]] static gltf::GltfDocument3D readDocument(const assets::Manager::Request& request, const gltf::GltfExtensions3D& extensions);
    static void warnOfSkippedParts(const ModelData3D& data);
    void checkCopy(const nodes3d::Node3D& root) const;
    void checkMeshComponent(const nodes::Component& component) const;
    // Returns the nodes of the tree that show what the last query of a frustum found, without the ones whose keys passed before, and adds their keys to those.
    std::vector<nodes3d::Node3D> takeReached(const RenderWorld3D& world, const nodes3d::NodeTree3D& tree, std::unordered_set<std::uint64_t>& passed) const;
    void addModelType(core::Engine& engine);
    void addLightProfileType(core::Engine& engine);
    void addVertexAnimationType(core::Engine& engine);
    void addMaterialType(core::Engine& engine, core::Lifetime owner);
    void addSplatsType(core::Engine& engine);
    void addVolumeType(core::Engine& engine);
    void addModelViews(core::Engine& engine);

    // Adds the debug drawings `skeletons3d`, `cameras3d`, `paths3d` and `markers3d` of what the nodes of the worlds hold.
    void addNodeDrawers(nodes::NodesPlugin& plugin);

    // Calls the body with each tree whose render world the view of a debug drawing shows.
    void forEachDrawnTree(nodes::NodesPlugin& plugin, const DebugDraw3D& draw, const std::function<void(nodes::NodeTree&)>& body) const;
    void addDebugViewCommand(core::Engine& engine);
    [[nodiscard]] std::string runDebugViewCommand(const core::Json& arguments);

    void checkEnvironmentComponent(const nodes::Component& component) const;
    void checkLightComponent(const nodes::Component& component) const;
    void checkDecalComponent(const nodes::Component& component) const;
    void checkReflectionProbeComponent(const nodes::Component& component) const;
    void checkLightProbeGridComponent(const nodes::Component& component) const;
    void checkFogVolumeComponent(const nodes::Component& component) const;
    void checkCameraComponent(const nodes::Component& component) const;
    void checkRunning() const;

    static constexpr math::Color kDrawnNodesColor{1.0F, 0.82F, 0.36F, 1.0F};

    // The first node of a copy of a model along the ray that takes the action, with its behavior, or nothing.
    struct Reached;
    [[nodiscard]] std::optional<Reached> findReached(const RenderWorld3D& world, const math::Ray3D& ray, std::uint32_t layers, bool hovering);

    // A view that adapts its exposure keeps moving it, a capture draws over several frames and a view waits for the shader packages of 3D to read, so an app that redraws on change keeps drawing while one does.
    [[nodiscard]] bool isMoving() const;

    RenderSettings3D settings;
    std::unique_ptr<Shaders3D> shaders;

    // The hold of the start of the app while the index of the shader packages of 3D is on its way, and the longest it lasts.
    static constexpr double kIndexSeconds = 15.0;

    // The frames in a second that look smooth, which the adaptive quality keeps for an app that asks for no frame rate.
    static constexpr double kSmoothFrameRate = 60.0;
    std::unique_ptr<core::LifetimeSource> indexHold;
    Renderer3D renderer;
    std::unique_ptr<GuiPanels3DService> guiPanelsService;
    std::unique_ptr<Materials3DService> materialsService;
    std::unique_ptr<Meshes3DService> meshesService;
    std::unique_ptr<Models3DService> modelsService;
    std::unique_ptr<LightProbes3DService> lightProbesService;
    std::unique_ptr<LightProfiles3DService> lightProfilesService;
    std::unique_ptr<RenderWorlds3DService> renderWorldsService;
    std::unique_ptr<Cameras3DService> camerasService;
    std::unique_ptr<Views3DService> viewsService;
    std::unique_ptr<ModelMedia3D> media;
    std::unique_ptr<ModelCopies3D> copies;
    std::unique_ptr<ModelPrefabs3D> prefabs;
    std::unique_ptr<MaterialTrack3D> materialTrack;
    std::unique_ptr<VideoTrack3D> videoTrack;
    std::unique_ptr<SoundTrack3D> soundTrack;
    std::unique_ptr<Parameters3DService> parametersService;
    std::unique_ptr<Passes3DService> passesService;
    std::unique_ptr<PostEffects3DService> postEffectsService;
    std::unique_ptr<ToneMappings3DService> toneMappingsService;
    std::unique_ptr<Antialiasings3DService> antialiasingsService;
    std::unique_ptr<ViewEffects3DService> viewEffectsService;
    std::unique_ptr<PickSources3DService> pickSourcesService;
    std::unique_ptr<BehaviorOperations3DService> behaviorOperationsService;
    std::unique_ptr<core::NamedRegistry<CameraControls3DProvider, CameraControl3DClient>> cameraControls;
    std::vector<core::Connection> transitions;
    std::shared_ptr<LodGroupComponent3D> lodGroups;
    std::shared_ptr<ClipGroupComponent3D> clipGroups;
    std::shared_ptr<MeshComponent3D> mesh;
    std::shared_ptr<EnvironmentComponent3D> environment;
    std::shared_ptr<LightComponent3D> light;
    std::shared_ptr<DecalComponent3D> decal;
    std::shared_ptr<ReflectionProbeComponent3D> reflectionProbe;
    std::shared_ptr<LightProbeGridComponent3D> lightProbeGrid;
    std::shared_ptr<TimeOfDayComponent3D> timeOfDay;
    std::shared_ptr<FogVolumeComponent3D> fogVolume;
    std::shared_ptr<CameraComponent3D> camera;
    std::shared_ptr<BillboardKit3D> billboards;
    std::shared_ptr<StrokeKit3D> strokes;
    std::shared_ptr<WaterKit3D> waters;
    std::shared_ptr<VolumeKit3D> volumeKit;
    std::shared_ptr<PointCloudKit3D> cloudKit;
    nodes3d::BehaviorOperations3D behaviorOperations;
    std::shared_ptr<BehaviorComponent3D> behavior;
    std::vector<RenderWorld3D::Hit> hits;
    std::vector<RenderWorld3D::Reached> reachedInstances;
    std::shared_ptr<SpriteComponent3D> sprites;
    std::shared_ptr<LineComponent3D> lines;
    std::shared_ptr<PointComponent3D> points;
    std::shared_ptr<PointCloudComponent3D> pointClouds;
    std::shared_ptr<TextComponent3D> texts;
    text::FontLibrary* fonts = nullptr;
    std::shared_ptr<WorldPointers3D> worldPointers;
    std::shared_ptr<PointerComponent3D> nodePointers;
    std::shared_ptr<VisibilityComponent3D> visibility;
    std::shared_ptr<VolumeComponent3D> volumes;
    std::shared_ptr<GuiPanels3D> panels;
    std::shared_ptr<GuiPanelComponent3D> guiPanels;
    std::shared_ptr<WorldInspector3D> worldInspector;
    std::vector<std::weak_ptr<ModelAtlas3D>> modelAtlases;
    std::shared_ptr<const nodes::ComponentType> animators;
    std::shared_ptr<const nodes::ComponentType> boneAttachments;
    core::Connection meshPicks;
    core::Connection modelViews;
    core::Connection modelPreviews;
    HaylenObject lifetimesObject{};
    HaylenObject viewportObject{};
    HaylenObject imageDecodersObject{};
    HaylenObject inputObject{};
    HaylenObject gltfObject{};
    HaylenObject nodesObject{};
    HaylenObject drawingsObject{};
    HaylenObject animationObject{};
    HaylenObject tracksObject{};
    HaylenObject uiObject{};
    HaylenObject surfacesObject{};
    HaylenObject fontsObject{};
    HaylenObject mixerObject{};
    HaylenObject soundDecodersObject{};

    // Whether the swapchains of the GPU device hold extended range, which the device settles when it is made.
    bool extendedRange = false;

    // The time of the frames up to which the kept lines of the debug drawing of code advanced.
    double linesTime = 0.0;

    // Whether a frame of the app was complete, so the splash screen gave way to it.
    bool appShown = false;
};

} // namespace haylen::graphics3d
