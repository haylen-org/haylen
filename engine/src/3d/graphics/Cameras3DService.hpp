#pragma once

#include <memory>
#include <vector>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Cameras3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

class Graphics3DPlugin;

// The provider of `haylen.graphics3d.Cameras3D`, which keeps the cameras of plugins by their handles until they are released or their owners end.
class Cameras3DService final : public Cameras3DProvider {
  public:
    explicit Cameras3DService(const Graphics3DPlugin& graphics) noexcept : plugin(graphics) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every camera once the plugin stops, before its renderer stops.
    void stop();

    // Returns the camera of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] Camera3D& get(HaylenHandle camera) const;

    [[nodiscard]] Cameras3DClient::Options getDefaults() override;
    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Cameras3DClient::Options& options) override;
    void setOptions(HaylenHandle camera, const Cameras3DClient::Options& options) override;
    void setPose(HaylenHandle camera, math::Vec3 position, math::Quat rotation) override;
    void cut(HaylenHandle camera) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle camera) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle camera) override;

  private:
    [[nodiscard]] HaylenHandle add(const Camera3D& camera, HaylenOwner owner);

    // Gives a camera the options that the contract hands over and leaves every other one as it is.
    void apply(const Cameras3DClient::Options& options, Camera3D& camera) const;
    static void place(Camera3D& camera, math::Vec3 position, math::Quat rotation);

    const Graphics3DPlugin& plugin;
    core::Engine* engine = nullptr;

    // The camera whose texts and names of effects the last answer of `getDefaults` points at.
    Camera3D defaults{};
    std::vector<HaylenString> defaultEffects;

    // Each camera stands at an address of its own, which an instance of the contract names for as long as the handle holds it.
    core::OwnedEntries<std::shared_ptr<Camera3D>> cameras{[](const std::shared_ptr<Camera3D>&) {}};
};

} // namespace haylen::graphics3d
