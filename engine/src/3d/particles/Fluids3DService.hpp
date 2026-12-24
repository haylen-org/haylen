#pragma once

#include <cstdint>
#include <string_view>

#include "3d/particles/SimulationsService3D.hpp"
#include "haylen/3d/particles/Fluid3D.hpp"
#include "haylen/3d/particles/Fluids3DClient.hpp"
#include "haylen/3d/particles/Fluids3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenParticles3D.h"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// The types of the fluids of plugins.
struct FluidTypes3D {
    using Provider = Fluids3DProvider;
    using Simulation = Fluid3D;
    using ContractObstacle = HaylenParticles3DFluids3DObstacle;

    static constexpr std::string_view kName = "fluid";

    [[nodiscard]] static Fluid3D::Obstacle toObstacle(const ContractObstacle& given) noexcept;
};

// The provider of `haylen.particles3d.Fluids3D`, which makes liquids and pours their particles.
class Fluids3DService final : public SimulationsService3D<FluidTypes3D> {
  public:
    using SimulationsService3D::SimulationsService3D;

    [[nodiscard]] Fluids3DClient::Options getDefaults() noexcept override;
    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Fluids3DClient::Options& options) override;
    [[nodiscard]] Fluids3DClient::Description describe(HaylenHandle fluid) override;
    [[nodiscard]] bool spawn(HaylenHandle fluid, math::Vec3 position, math::Vec3 velocity) override;
    [[nodiscard]] std::uint32_t fill(HaylenHandle fluid, math::Box3D area, math::Vec3 velocity) override;
    void clear(HaylenHandle fluid) override;
    void setViscosity(HaylenHandle fluid, float viscosity) override;

  private:
    [[nodiscard]] static Fluid3D::Options toOptions(const Fluids3DClient::Options& given);
};

} // namespace haylen::particles3d
