#pragma once

#include "haylen/3d/particles/Emitters3DClient.hpp"
#include "haylen/3d/particles/Emitters3DProvider.hpp"
#include "haylen/3d/particles/ParticleEffect3D.hpp"
#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/3d/particles/ParticleSystem3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "particles/EmittersService.hpp"

namespace haylen::particles3d {

// The types of the emitters of 3D.
struct EmitterTypes3D {
    using Provider = Emitters3DProvider;
    using Client = Emitters3DClient;
    using Plugin = Particles3DPlugin;
    using Effect = particles3d::ParticleEffect3D;
    using Emitter = particles3d::ParticleEmitter3D;

    [[nodiscard]] static bool isEmitting(const Emitter& emitter) noexcept {
        return emitter.isEmitting();
    }
    static void setEmitting(Emitter& emitter, bool value) noexcept {
        emitter.setEmitting(value);
    }
};

// The provider of `haylen.particles3d.Emitters3D`, through which plugins play effects in the 3D nodes and burst, stop, restart and count their emitters.
class Emitters3DService final : public particles::EmittersService<EmitterTypes3D> {
  public:
    using EmittersService::EmittersService;
};

} // namespace haylen::particles3d
