#pragma once

#include "3d/physics/ServiceTypes3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/SoundOcclusion3D.hpp"
#include "haylen/3d/physics/SoundOcclusions3DClient.hpp"
#include "haylen/3d/physics/SoundOcclusions3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "physics/WorldParts.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::physics3d {

class Worlds3DService;

// The provider of `haylen.physics3d.SoundOcclusions3D`, through which plugins muffle the voices of the mixer of the app that the bodies of a 3D world hide from the listener.
class SoundOcclusions3DService final : public SoundOcclusions3DProvider {
  public:
    explicit SoundOcclusions3DService(Worlds3DService& worldsService) noexcept : worlds(worldsService) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes and whose mixer plays the voices, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Removes the occlusions of plugins once the plugin stops.
    void stop() {
        occlusions.clear();
        engine = nullptr;
    }

    [[nodiscard]] SoundOcclusions3DClient::Options getDefaultOptions() noexcept override;
    [[nodiscard]] HaylenHandle add(HaylenHandle world, HaylenOwner owner, const SoundOcclusions3DClient::Options& options) override;
    void configure(HaylenHandle occlusion, const SoundOcclusions3DClient::Options& options) override;
    void addVoice(HaylenHandle occlusion, HaylenHandle voice) override;
    void removeVoice(HaylenHandle occlusion, HaylenHandle voice) override;
    [[nodiscard]] float getBlocked(HaylenHandle occlusion, HaylenHandle voice) override;
    void remove(HaylenHandle occlusion) override;

  private:
    [[nodiscard]] static SoundOcclusion3D::Options readOptions(PhysicsWorld3D& world, const SoundOcclusions3DClient::Options& options);

    Worlds3DService& worlds;
    core::Engine* engine = nullptr;
    physics::WorldParts<ServiceTypes3D, SoundOcclusion3D> occlusions{"occlusion of sounds"};
};

} // namespace haylen::physics3d
