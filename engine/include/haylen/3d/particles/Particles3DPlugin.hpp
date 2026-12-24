#pragma once

#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/particles/Cloth3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/Fluid3D.hpp"
#include "haylen/3d/particles/MeshShape3D.hpp"
#include "haylen/3d/particles/Module3DClient.hpp"
#include "haylen/3d/particles/Modules3DProvider.hpp"
#include "haylen/3d/particles/ParticleEffect3D.hpp"
#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/3d/particles/ParticleSystem3D.hpp"
#include "haylen/3d/particles/Trail3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Json.hpp"
#include "haylen/core/LiveObjects.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/nodes/Component.hpp"

namespace haylen::core {
class JobSystem;
template <typename Provider, typename Client> class NamedRegistry;
} // namespace haylen::core

namespace haylen::gltf {
class GltfExtensions3D;
}

namespace haylen::io {
class Package;
}

namespace haylen::particles3d {

class Cloths3DService;
class Emitters3DService;
class Fluids3DService;
class ParticleKit3D;
class ParticlesComponent3D;

// Makes the emitters, the systems, the trails, the fluids and the cloths of 3D, whose particles draw in the render worlds of 3D and collide with the worlds of 3D physics. It registers the `particles3d` asset type for the effects of `.particles3d` files, whose textures, models and sounds load as assets of the cache and whose modules resolve before the effect is finalized, and the `particles3d` component type of 3D nodes, and provides the registry `haylen.particles3d.Modules3D` of the modules of particles that plugins add by name, the services `haylen.particles3d.Cloths3D` and `haylen.particles3d.Fluids3D`, which make their cloths and liquids, and the service `haylen.particles3d.Emitters3D`, through which they play effects in the nodes and steer their emitters. An app that redraws on change draws while one of its emitters, systems, trails, fluids or cloths lives.
class Particles3DPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.particles3d.Particles3D";

    // The name of the asset type and of the component type.
    static constexpr std::string_view kType = "particles3d";

    Particles3DPlugin();
    ~Particles3DPlugin() override;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

    // Lets go of the uniforms of the compute programs in the stage `haylen.stage.endFrame`, after the dispatches of the frame.
    void endFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // Whether the emitters, the fluids and the cloths that ask for the simulation on the GPU run on it, or `Fallback` with the reason when they simulate on the CPU, and the most particles that such an emitter holds on this device, since one that asks for more holds that many.
    struct Support {
        graphics3d::ViewEffect3D::Support::State state = graphics3d::ViewEffect3D::Support::State::Supported;
        std::string reason{};
        std::size_t maxParticles = 0;
    };

    // Throws `std::logic_error` while the plugin does not run.
    [[nodiscard]] Support getSupport() const;

    // Makes an emitter, a system or a trail that draws once `graphics3d::RenderWorld3D::addPart` takes it. The same seed repeats the same particles. They throw as the constructors of their classes do, and `std::logic_error` while the plugin does not run.
    [[nodiscard]] std::shared_ptr<ParticleEmitter3D> makeEmitter(EmitterConfig3D config, std::uint64_t seed = 0);
    [[nodiscard]] std::shared_ptr<ParticleSystem3D> makeSystem(const ParticleEffect3D& effect, std::uint64_t seed = 0);
    [[nodiscard]] std::shared_ptr<Trail3D> makeTrail(Trail3D::Options options);

    // Makes a liquid whose mesh draws as any other. Throws as the constructor of `Fluid3D` does, and `std::logic_error` while the plugin does not run.
    [[nodiscard]] std::shared_ptr<Fluid3D> makeFluid(const Fluid3D::Options& options);

    // Makes a cloth of the vertices and triangles of a mesh, whose mesh draws as any other. Throws as the constructor of `Cloth3D` does, and `std::logic_error` while the plugin does not run.
    [[nodiscard]] std::shared_ptr<Cloth3D> makeCloth(const graphics3d::MeshData3D& data, const Cloth3D::Options& options);

    // Plays an effect made in code, or the particles of one emitter, in a `particles3d` component, which saving leaves out. Both throw `std::invalid_argument` for a component of another type or no effect.
    void setEffect(const nodes::Component& component, std::shared_ptr<const ParticleEffect3D> effect) const;
    void setEmitter(const nodes::Component& component, const EmitterConfig3D& config) const;

    // Finds the module of a plugin that `haylen.particles3d.Modules3D` holds under the name, for the `modules` of an emitter. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a name that no module holds.
    [[nodiscard]] EmitterConfig3D::Module findModule(std::string_view name) const;

    // The system that plays the effect of a `particles3d` component, or the emitter that plays its particles, of which one is set while it plays, placed at the node as it stands now. Throws `std::invalid_argument` for a component of another type.
    [[nodiscard]] std::shared_ptr<ParticleSystem3D> getSystem(const nodes::Component& component) const;
    [[nodiscard]] std::shared_ptr<ParticleEmitter3D> getEmitter(const nodes::Component& component) const;

  private:
    void addEffectType(core::Engine& engine);

    // Reads the shape of a mesh of a glTF file of the package, which builds none of its textures.
    [[nodiscard]] static std::shared_ptr<MeshShape3D> readShape(const io::Package& package, const gltf::GltfExtensions3D& extensions, const ParticleEffect3D::MeshFile& file, const MeshShape3D::Options& options);

    // The options of the load go to the textures of the effect alone, on top of those that the file gives them.
    [[nodiscard]] static core::Json assetOptions(const ParticleEffect3D::AssetFile& file, const core::Json& loadOptions);

    // Throws `std::invalid_argument` unless the component is of the `particles3d` type.
    void requireType(const nodes::Component& component) const;
    [[nodiscard]] const std::shared_ptr<ParticleKit3D>& requireKit() const;

    // Whether an emitter, a system, a trail, a fluid or a cloth lives, which its next update moves.
    [[nodiscard]] bool isMoving() const;

    core::LiveObjects<ParticleEmitter3D> emitters;
    core::LiveObjects<ParticleSystem3D> systems;
    core::LiveObjects<Trail3D> trails;
    core::LiveObjects<Fluid3D> fluids;
    core::LiveObjects<Cloth3D> cloths;
    core::JobSystem* jobs = nullptr;
    std::shared_ptr<ParticleKit3D> kit;
    std::shared_ptr<const ParticlesComponent3D> particles;
    std::unique_ptr<core::NamedRegistry<Modules3DProvider, Module3DClient>> modules;
    std::unique_ptr<Cloths3DService> clothsService;
    std::unique_ptr<Fluids3DService> fluidsService;
    std::unique_ptr<Emitters3DService> emittersService;
    HaylenObject gltfObject{};
    HaylenObject graphicsObject{};
    HaylenObject meshesObject{};
    HaylenObject physicsObject{};
    HaylenObject mixerObject{};
    HaylenObject nodesObject{};
    HaylenObject lifetimesObject{};
};

} // namespace haylen::particles3d
