#pragma once

#include "haylen/3d/particles/Effect3D.hpp"
#include "haylen/3d/particles/Emitter3D.hpp"
#include "haylen/3d/particles/Emitters3DClient.hpp"
#include "haylen/3d/particles/Emitters3DProvider.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/3d/particles/System3D.hpp"
#include "particles/EmittersService.hpp"

namespace haylen::particles3d {

// The types of the emitters of 3D.
struct EmitterTypes3D {
    using Provider = Emitters3DProvider;
    using Client = Emitters3DClient;
    using Plugin = Particles3DPlugin;
    using Effect = particles3d::Effect3D;
    using Emitter = particles3d::Emitter3D;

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
