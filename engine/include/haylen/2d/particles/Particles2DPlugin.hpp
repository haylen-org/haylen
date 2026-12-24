#pragma once

#include <memory>

#include "haylen/2d/particles/Emitter.hpp"
#include "haylen/2d/particles/EmitterConfig.hpp"
#include "haylen/2d/particles/GpuSimulation2D.hpp"
#include "haylen/2d/particles/ImageShape.hpp"
#include "haylen/2d/particles/ModuleClient.hpp"
#include "haylen/2d/particles/ModulesProvider.hpp"
#include "haylen/2d/particles/System.hpp"
#include "haylen/2d/particles/Trail.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Json.hpp"
#include "haylen/core/LiveObjects.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::core {
template <typename Provider, typename Client> class NamedRegistry;
} // namespace haylen::core

namespace haylen::particles2d {

struct Effect;
class Emitters2DService;
class ParticlesComponent2D;

// Registers the `particles2d` asset type for the particle effects of `.particles` files, whose textures load as textures of the cache and whose modules resolve before the effect is finalized, and the `imageShape2d` asset type that image shapes of emitters load as. It registers the `particles2d` component type of 2D nodes in the nodes plugin, and provides the registry `haylen.particles2d.Modules` of the modules of particles that plugins add by name and the service `haylen.particles2d.Emitters2D`, through which they play effects in the nodes and steer their emitters. It follows the emitters, systems and trails that the app creates, so an app that redraws on change draws while one of them lives.
class Particles2DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.particles2d.Particles2D";

    Particles2DPlugin();
    ~Particles2DPlugin() override;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    // Starts the uniform blocks of the GPU simulation for the next frame in the stage `haylen.stage.endFrame`, once the composer submitted the frame.
    void endFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // The simulation of the emitters whose `simulation` is `gpu`, which every emitter, system and component that the plugin or the particles module makes takes.
    [[nodiscard]] const std::shared_ptr<GpuSimulation2D>& getGpuSimulation() const noexcept {
        return gpuSimulation;
    }

    void track(const std::shared_ptr<Emitter>& emitter);
    void track(const std::shared_ptr<System>& system);
    void track(const std::shared_ptr<Trail>& trail);

    // Plays an effect made in code, or the particles of one emitter, in a `particles2d` component, which saving leaves out. Both throw `std::invalid_argument` for a component of another type or no effect.
    void setEffect(const nodes::Component& component, std::shared_ptr<const Effect> effect) const;
    void setEmitter(const nodes::Component& component, const EmitterConfig& config) const;

    // Finds the module of a plugin that `haylen.particles2d.Modules` holds under the name, for the `modules` of an emitter. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a name that no module holds.
    [[nodiscard]] EmitterConfig::Module findModule(std::string_view name) const;

    // The system that plays the effect of a `particles2d` component, or the emitter that plays its particles, of which one is set while it plays, placed at the node as it stands now. Throws `std::invalid_argument` for a component of another type.
    [[nodiscard]] std::shared_ptr<System> getSystem(const nodes::Component& component) const;
    [[nodiscard]] std::shared_ptr<Emitter> getEmitter(const nodes::Component& component) const;

  private:
    // Throws `std::invalid_argument` unless the component is of the `particles2d` type.
    void requireType(const nodes::Component& component) const;

    // Whether an emitter, a system or a trail lives, which its next update moves.
    [[nodiscard]] bool isMoving() const;

    [[nodiscard]] static core::Json normalizeEffectOptions(const core::Json& options);
    [[nodiscard]] static core::Json textureOptions(const core::Json& fileOptions, const core::Json& loadOptions);
    [[nodiscard]] static ImageShape::Options shapeOptionsFromJson(const core::Json& options);

    core::LiveObjects<Emitter> emitters;
    core::LiveObjects<System> systems;
    core::LiveObjects<Trail> trails;
    std::shared_ptr<GpuSimulation2D> gpuSimulation;
    std::shared_ptr<const ParticlesComponent2D> particles;
    std::unique_ptr<core::NamedRegistry<ModulesProvider, ModuleClient>> modules;
    std::unique_ptr<Emitters2DService> emittersService;
    HaylenObject nodesObject{};
    HaylenObject lifetimesObject{};
    HaylenObject imageDecodersObject{};
};

} // namespace haylen::particles2d
