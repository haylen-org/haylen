#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

#include "core/OwnedEntries.hpp"
#include "core/PendingCallbacks.hpp"
#include "haylen/3d/gltf/GltfLimits3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/Models3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

class Graphics3DPlugin;
class Materials3DService;
class Meshes3DService;

// The provider of `haylen.graphics3d.Models3D`, which keeps the models of plugins by their handles until they are released or their owners end.
class Models3DService final : public Models3DProvider {
  public:
    Models3DService(Graphics3DPlugin& graphics, Meshes3DService& meshSource, Materials3DService& materialSource) noexcept : plugin(graphics), meshes(meshSource), materials(materialSource) {}

    // Takes the engine, whose jobs decode the files, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every model and of every decode that runs, whose callback nothing invokes any more.
    void stop();

    // Returns the model of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] const Model3D& get(HaylenHandle model) const;

    // Hands a model out under a handle of its own.
    [[nodiscard]] HaylenHandle add(const Model3D& model, const core::Lifetime& owner);

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Models3DClient::Options& options) override;
    void decode(varn_dataview* encoded, const Models3DClient::DecodeOptions& options, HaylenOwner owner, HaylenCallback decoded) override;
    [[nodiscard]] Models3DClient::Description describe(HaylenHandle model) override;
    [[nodiscard]] HaylenHandle getMesh(HaylenHandle model, std::uint32_t mesh, HaylenOwner owner) override;
    [[nodiscard]] HaylenHandle getMaterial(HaylenHandle model, std::uint32_t material, HaylenOwner owner) override;
    [[nodiscard]] std::uint32_t findMaterial(HaylenHandle model, std::string_view name) override;
    [[nodiscard]] std::uint64_t instantiate(HaylenHandle model, std::uint64_t tree, std::uint64_t parent) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle model) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle model) override;

  private:
    // A limit of 0 keeps the value of `gltf::GltfLimits3D`, and one past what this machine counts is the most that it counts.
    [[nodiscard]] static gltf::GltfLimits3D toLimits(const Models3DClient::Limits& given);
    void beginDecode(HaylenHandle waiting, varn_dataview* encoded, const Models3DClient::DecodeOptions& options, const core::Lifetime& owner);
    void finish(HaylenHandle callback, const core::Lifetime& owner, const core::Result<std::shared_ptr<const ModelData3D>>& data);

    Graphics3DPlugin& plugin;
    Meshes3DService& meshes;
    Materials3DService& materials;
    core::Engine* engine = nullptr;

    // Each model stands at an address of its own, which an instance of the contract names for as long as the handle holds it.
    core::OwnedEntries<std::shared_ptr<Model3D>> models{[](const std::shared_ptr<Model3D>&) {}};
    core::PendingCallbacks decodes;
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics3d
