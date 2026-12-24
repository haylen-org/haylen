#pragma once

#include "haylen/2d/particles/Effect.hpp"
#include "haylen/2d/particles/Emitter.hpp"
#include "haylen/2d/particles/Emitters2DClient.hpp"
#include "haylen/2d/particles/Emitters2DProvider.hpp"
#include "haylen/2d/particles/Particles2DPlugin.hpp"
#include "haylen/2d/particles/System.hpp"
#include "particles/EmittersService.hpp"

namespace haylen::particles2d {

// The types of the emitters of 2D.
struct EmitterTypes2D {
    using Provider = Emitters2DProvider;
    using Client = Emitters2DClient;
    using Plugin = Particles2DPlugin;
    using Effect = particles2d::Effect;
    using Emitter = particles2d::Emitter;

    [[nodiscard]] static bool isEmitting(const Emitter& emitter) noexcept {
        return emitter.emitting;
    }
    static void setEmitting(Emitter& emitter, bool value) noexcept {
        emitter.emitting = value;
    }
};

// The provider of `haylen.particles2d.Emitters2D`, through which plugins play effects in the 2D nodes and burst, stop, restart and count their emitters.
class Emitters2DService final : public particles::EmittersService<EmitterTypes2D> {
  public:
    using EmittersService::EmittersService;
};

} // namespace haylen::particles2d
