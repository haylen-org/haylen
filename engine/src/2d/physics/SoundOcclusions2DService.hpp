#pragma once

#include "2d/physics/ServiceTypes2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/SoundOcclusion2D.hpp"
#include "haylen/2d/physics/SoundOcclusions2DClient.hpp"
#include "haylen/2d/physics/SoundOcclusions2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "physics/WorldParts.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::physics2d {

class Worlds2DService;

// The provider of `haylen.physics2d.SoundOcclusions2D`, through which plugins muffle the voices of the mixer of the app that the bodies of a 2D world hide from the listener.
class SoundOcclusions2DService final : public SoundOcclusions2DProvider {
  public:
    explicit SoundOcclusions2DService(Worlds2DService& worldsService) noexcept : worlds(worldsService) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes and whose mixer plays the voices, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Removes the occlusions of plugins once the plugin stops.
    void stop() {
        occlusions.clear();
        engine = nullptr;
    }

    [[nodiscard]] SoundOcclusions2DClient::Options getDefaultOptions() noexcept override;
    [[nodiscard]] HaylenHandle add(HaylenHandle world, HaylenOwner owner, const SoundOcclusions2DClient::Options& options) override;
    void configure(HaylenHandle occlusion, const SoundOcclusions2DClient::Options& options) override;
    void addVoice(HaylenHandle occlusion, HaylenHandle voice) override;
    void removeVoice(HaylenHandle occlusion, HaylenHandle voice) override;
    [[nodiscard]] float getBlocked(HaylenHandle occlusion, HaylenHandle voice) override;
    void remove(HaylenHandle occlusion) override;

  private:
    [[nodiscard]] static SoundOcclusion2D::Options readOptions(PhysicsWorld2D& world, const SoundOcclusions2DClient::Options& options);

    Worlds2DService& worlds;
    core::Engine* engine = nullptr;
    physics::WorldParts<ServiceTypes2D, SoundOcclusion2D> occlusions{"occlusion of sounds"};
};

} // namespace haylen::physics2d
