#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/graphics/LightInstance3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/RenderWorlds3DProvider.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Mat4.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

class Graphics3DPlugin;
class Materials3DService;
class Meshes3DService;
class LightProfiles3DService;
class Models3DService;

// The provider of `haylen.graphics3d.RenderWorlds3D`, which keeps the worlds of plugins, and the instances, the lights and the holds that plugins added to any world, by their handles until they are removed or their owners end.
class RenderWorlds3DService final : public RenderWorlds3DProvider {
  public:
    RenderWorlds3DService(Graphics3DPlugin& graphics, const Meshes3DService& meshSource, const Models3DService& modelSource, const Materials3DService& materialSource, const LightProfiles3DService& profileSource) noexcept : plugin(graphics), meshes(meshSource), models(modelSource), materials(materialSource), profiles(profileSource) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Takes the instances, the lights and the holds out of their worlds and lets go of every world once the plugin stops, before its renderer stops.
    void stop();

    // Returns the world of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released, whose owner ended or whose tree is gone.
    [[nodiscard]] std::shared_ptr<RenderWorld3D> get(HaylenHandle world) const;

    // An instance of a plugin, with the place of one of its meshes in its space.
    struct Shown {
        HaylenHandle instance = 0;
        math::Mat4 local = math::Mat4::identity();
    };

    // Finds the instance of a plugin that shows the mesh instance of the world, or nothing for one that no plugin added.
    [[nodiscard]] std::optional<Shown> findInstance(const RenderWorld3D& world, MeshInstance3D instance) const;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const RenderWorlds3DClient::WorldOptions& options) override;
    [[nodiscard]] HaylenHandle getOfTree(std::uint64_t tree, HaylenOwner owner) override;
    [[nodiscard]] RenderWorlds3DClient::Options getDefaults() noexcept override;
    [[nodiscard]] RenderWorlds3DClient::Light getDefaultLight() noexcept override;
    [[nodiscard]] HaylenHandle addMesh(HaylenHandle world, HaylenHandle mesh, const math::Mat4& transform, const RenderWorlds3DClient::Options& options, HaylenOwner owner) override;
    [[nodiscard]] HaylenHandle addModel(HaylenHandle world, HaylenHandle model, const math::Mat4& transform, const RenderWorlds3DClient::Options& options, HaylenOwner owner) override;
    void setOptions(HaylenHandle instance, const RenderWorlds3DClient::Options& options) override;
    void setTransforms(std::span<const HaylenHandle> instances, varn_dataview* values) override;
    void writeTransforms(std::span<const HaylenHandle> instances, varn_dataview* values) override;
    void teleport(HaylenHandle instance, const math::Mat4& transform) override;
    void show(HaylenHandle instance) override;
    void hide(HaylenHandle instance) override;
    void setMesh(HaylenHandle instance, HaylenHandle mesh) override;
    void setPalette(HaylenHandle instance, varn_dataview* rows) override;
    void setMorphWeights(HaylenHandle instance, std::span<const float> weights) override;
    void setCopies(HaylenHandle instance, varn_dataview* matrices, const RenderWorlds3DClient::Copies& copies) override;
    void clearCopies(HaylenHandle instance) override;
    void remove(HaylenHandle instance) override;
    [[nodiscard]] HaylenHandle addLight(HaylenHandle world, const RenderWorlds3DClient::Light& light, HaylenOwner owner) override;
    void setLight(HaylenHandle light, const RenderWorlds3DClient::Light& value) override;
    void removeLight(HaylenHandle light) override;
    [[nodiscard]] HaylenHandle holdLoading(HaylenHandle world, HaylenOwner owner) override;
    void releaseLoading(HaylenHandle hold) override;
    [[nodiscard]] RenderWorlds3DClient::LightSample sampleLightProbes(HaylenHandle world, math::Vec3 point, math::Vec3 normal, std::uint32_t layers, varn_dataview* harmonics) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle world) override;

  private:
    // A world, which its handle holds unless a tree of nodes does.
    struct Held {
        std::shared_ptr<RenderWorld3D> kept;
        std::weak_ptr<RenderWorld3D> world;
    };

    // A mesh or a cloud of splats that an instance draws: its place in the space of the instance and the materials that the file of a model gives it.
    struct Part {
        MeshInstance3D instance{};
        math::Mat4 local = math::Mat4::identity();
        std::vector<Material3D> fileMaterials{};
    };

    // What one handle places in a world: the one part of a mesh, or the parts of a model, with the scale that a position and a rotation keep.
    struct Placed {
        std::weak_ptr<RenderWorld3D> world;
        std::vector<Part> parts{};
        RenderWorld3D::Scale scale{};
        bool model = false;
    };

    struct PlacedLight {
        std::weak_ptr<RenderWorld3D> world;
        LightInstance3D light{};
    };

    struct PlacedHold {
        std::weak_ptr<RenderWorld3D> world;
        std::shared_ptr<RenderWorld3D::Part> part;
    };

    [[nodiscard]] Placed& find(HaylenHandle instance) const;

    // The world of an instance, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` once the world or a part of the instance is gone.
    [[nodiscard]] static std::shared_ptr<RenderWorld3D> requireWorld(const Placed& placed);

    // The one part of an instance of a mesh, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for an instance of a model.
    [[nodiscard]] static MeshInstance3D requireMesh(const Placed& placed);

    [[nodiscard]] HaylenHandle keep(Placed placed, const core::Lifetime& owner);
    static void leave(const Placed& placed);
    static void leaveLight(const PlacedLight& placed);
    static void leaveHold(const PlacedHold& placed);

    void addPart(RenderWorld3D& world, const Model3D& model, std::size_t node, const math::Mat4& local, const RenderWorld3D::InstanceOptions& options, Placed& placed) const;
    [[nodiscard]] static math::Mat4 place(const Placed& placed, const Part& part, const math::Mat4& transform);
    static void checkPlace(const Placed& placed, const math::Mat4& transform);
    static void move(RenderWorld3D& world, const Placed& placed, const math::Mat4& transform);
    static void setVisible(const Placed& placed, bool visible);

    [[nodiscard]] RenderWorld3D::InstanceOptions readOptions(const RenderWorlds3DClient::Options& options) const;
    static void applyOptions(RenderWorld3D& world, const Part& part, const RenderWorld3D::InstanceOptions& options, bool model);
    [[nodiscard]] lighting3d::Light3D readLight(const RenderWorlds3DClient::Light& light) const;

    // The floats of a view, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for no view or for one of another count than `each` for every instance.
    [[nodiscard]] static std::span<const float> readFloats(varn_dataview* values, std::size_t instances, std::size_t each);

    Graphics3DPlugin& plugin;
    const Meshes3DService& meshes;
    const Models3DService& models;
    const Materials3DService& materials;
    const LightProfiles3DService& profiles;
    core::Engine* engine = nullptr;

    core::OwnedEntries<Held> worlds{[](const Held&) {}};

    // The instances stand at addresses of their own, so moving one writes the scale that it keeps in place.
    core::OwnedEntries<std::shared_ptr<Placed>> instances{[](const std::shared_ptr<Placed>& placed) { leave(*placed); }};
    core::OwnedEntries<PlacedLight> lights{[](const PlacedLight& placed) { leaveLight(placed); }};
    core::OwnedEntries<PlacedHold> holds{[](const PlacedHold& placed) { leaveHold(placed); }};
};

} // namespace haylen::graphics3d
