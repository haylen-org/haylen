#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/HeightField3D.hpp"
#include "haylen/3d/particles/MeshShape3D.hpp"
#include "haylen/3d/particles/ParticleEffect3D.hpp"
#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/3d/particles/ParticleSystem3D.hpp"

namespace haylen::particles3d {

// Reads an input as a `.particles3d` file and plays what reads for a few steps over a hill, whose particles must all keep finite places. Every effect that a file names is one of a few drops and every mesh a pyramid, and an effect that collides with a physics world ends after it is read, since the fuzzer holds none.
class Particles3DFuzzer final {
  public:
    static int run(const std::uint8_t* data, std::size_t size) {
        static const Particles3DFuzzer fuzzer;
        try {
            fuzzer.play(std::string_view(reinterpret_cast<const char*>(data), size));
        } catch (const std::invalid_argument&) {}
        return 0;
    }

  private:
    static constexpr float kStep = 1.0F / 30.0F;
    static constexpr int kSteps = 24;
    static constexpr std::string_view kDrops = R"({"rate": 0, "lifetime": 0.3, "speed": [0.5, 1]})";

    Particles3DFuzzer() : hill(std::make_shared<HeightField3D>(physics3d::CollisionShape3D::HeightField{.heights = {0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F}, .sampleCount = 3})) {}

    void play(std::string_view text) const {
        // clang-format off
        const ParticleEffect3D::Reader readFile = [](const std::string&) {
            return std::vector<std::uint8_t>(kDrops.begin(), kDrops.end());
        };
        const ParticleEffect3D::ShapeReader readShape = [this](const ParticleEffect3D::MeshFile&, const MeshShape3D::Options& options) {
            return std::make_shared<MeshShape3D>(pyramid, options);
        };
        // clang-format on
        ParticleEffect3D effect = ParticleEffect3D::parse(text, "fuzz.particles3d", readFile, readShape);
        bool plays = bound(effect.config);
        for (ParticleEffect3D::Part& part : effect.parts) {
            plays = bound(part.config) && plays;
        }

        if (!plays) {
            return;
        }

        ParticleSystem3D system(effect);
        system.setCollisionHeights(hill);
        for (int step = 0; step < kSteps; ++step) {
            system.update(kStep);
            for (std::size_t index = 0; index < system.getEmitterCount(); ++index) {
                check(*system.getEmitter(index));
            }
        }
    }

    // Keeps the emitters small, so an input runs within a moment, and tells whether none of them needs a physics world.
    [[nodiscard]] static bool bound(EmitterConfig3D& config) {
        config.maxParticles = std::min<std::size_t>(config.maxParticles, 64);
        config.prewarm = std::min(config.prewarm, 1.0F);
        bool plays = config.collision.type != EmitterConfig3D::Collision::Type::World;
        for (const EmitterConfig3D::SubEmitter& sub : config.subEmitters) {
            plays = bound(*sub.config) && plays;
        }

        for (const EmitterConfig3D::Observer& observer : config.observers) {
            if (observer.emission.config) {
                plays = bound(*observer.emission.config) && plays;
            }
        }

        return plays;
    }

    static void check(const ParticleEmitter3D& emitter) {
        for (std::size_t index = 0; index < emitter.getCount(); ++index) {
            const ParticleEmitter3D::Particle particle = emitter.getParticle(index);
            if (!particle.position.isFinite() || !std::isfinite(particle.age)) {
                std::abort();
            }
        }
    }

    std::shared_ptr<const HeightField3D> hill;
    graphics3d::MeshData3D pyramid{.positions = {{0.0F, 1.0F, 0.0F}, {1.0F, 0.0F, -1.0F}, {-1.0F, 0.0F, -1.0F}, {0.0F, 0.0F, 1.0F}}, .indices = {0, 1, 2, 0, 3, 1, 0, 2, 3, 1, 3, 2}};
};

} // namespace haylen::particles3d

// The entry point libFuzzer calls with each input it generates, which must either play or fail with the error of an effect that is not valid.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    return haylen::particles3d::Particles3DFuzzer::run(data, size);
}
