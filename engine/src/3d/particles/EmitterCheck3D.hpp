#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/FloatRange.hpp"

namespace haylen::particles3d {

// Checks the configuration of an emitter as a whole with the effects inside it before the emitter takes it, so a value that no simulation or draw can use never reaches one.
class EmitterCheck3D final {
  public:
    // The most points that the trails of one emitter hold together, which its ribbon draws in one mesh.
    static constexpr std::size_t kMaxTrailPoints = 131072;
    static constexpr float kMinimumCycle = 0.001F;
    static constexpr float kMaxPrewarm = 60.0F;

    // The observers keep one bit for each particle.
    static constexpr std::size_t kMaxObservers = 32;

    // The most particles of an emitter that simulates on the GPU, whose copies no memory of the CPU holds.
    static constexpr std::size_t kMaxGpuParticles = std::size_t{1} << 22U;

    // Throws `std::invalid_argument` with what the value needs.
    static void check(const EmitterConfig3D& config);

    // Throws `std::logic_error` with a sentence that names the module for one that left its registry while an emitter runs it.
    static void requireModule(const EmitterConfig3D::Module& module);

  private:
    static constexpr std::int64_t kMaxFirings = 65536;
    static constexpr std::int64_t kMaxFrames = 65536;
    static constexpr std::size_t kMaxTrailLength = 64;
    static constexpr std::size_t kMaxParticleLights = 256;

    // A full turn as a person writes it, which rounds up past `math::Math::kTau`. The particles leave in every direction from there on.
    static constexpr float kFullTurn = 6.2832F;

    // The effects inside a configuration simulate where the emitter does, whatever they name themselves.
    static void check(const EmitterConfig3D& config, EmitterConfig3D::Simulation simulation);

    // What the compute programs do not run, so an emitter that asks for the GPU plays the same on every device.
    static void checkGpu(const EmitterConfig3D& config);
    static void checkEmission(const EmitterConfig3D& config, EmitterConfig3D::Simulation simulation);
    static void checkBursts(const EmitterConfig3D& config);
    static void checkMotion(const EmitterConfig3D& config);
    static void checkForces(const EmitterConfig3D& config);
    static void checkCollision(const EmitterConfig3D& config, EmitterConfig3D::Simulation simulation);
    static void checkSize(const EmitterConfig3D& config);
    static void checkFrames(const EmitterConfig3D& config);
    static void checkColors(const EmitterConfig3D& config);
    static void checkTrail(const EmitterConfig3D& config);
    static void checkLights(const EmitterConfig3D& config);
    static void checkSurface(const EmitterConfig3D& config);
    static void checkShape(const EmitterConfig3D& config);
    static void checkModules(const EmitterConfig3D& config);
    static void checkSubEmitters(const EmitterConfig3D& config, EmitterConfig3D::Simulation simulation);
    static void checkObserver(const EmitterConfig3D::Observer& observer, EmitterConfig3D::Simulation simulation);
    static void checkAction(const EmitterConfig3D::Observer& observer, EmitterConfig3D::Simulation simulation);

    static void requireRange(std::string_view what, math::FloatRange range);
    static void requireSizes(std::string_view what, math::FloatRange range);
    [[nodiscard]] static bool isAtLeastZero(float value) noexcept;
    [[nodiscard]] static bool isShare(float value) noexcept;
    [[nodiscard]] static bool isFinite(math::Color color) noexcept;
    [[nodiscard]] static bool isFinite(const std::vector<math::Color>& colors) noexcept;
    [[nodiscard]] static bool isSpace(const math::Box3D& box) noexcept;
    [[nodiscard]] static bool isTurbulence(const EmitterConfig3D::Turbulence& turbulence) noexcept;
};

} // namespace haylen::particles3d
