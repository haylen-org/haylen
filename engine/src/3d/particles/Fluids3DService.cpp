#include "3d/particles/Fluids3DService.hpp"

#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/3d/particles/SimulationMode3D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/graphics/DeviceCalls.hpp"

namespace haylen::particles3d {

Fluid3D::Obstacle FluidTypes3D::toObstacle(const ContractObstacle& given) noexcept {
    const auto obstacle = Fluids3DClient::Obstacle::fromC(given);
    return {.position = obstacle.position, .radius = obstacle.radius, .velocity = obstacle.velocity};
}

Fluids3DClient::Options Fluids3DService::getDefaults() noexcept {
    const Fluid3D::Options options;
    return {
        .box = options.box,
        .radius = options.radius,
        .method = Fluids3DClient::Method::Sph,
        .simulation = SimulationMode3D::Gpu,
        .iterations = static_cast<std::uint32_t>(options.iterations),
        .viscosity = options.viscosity,
        .friction = options.friction,
        .restitution = options.restitution,
        .gravity = options.gravity,
        .maxSpeed = options.maxSpeed,
        .maxParticles = static_cast<std::uint32_t>(options.maxParticles),
    };
}

HaylenHandle Fluids3DService::create(HaylenOwner owner, const Fluids3DClient::Options& options) {
    const Fluid3D::Options settings = toOptions(options);
    return add(graphics::DeviceCalls::run([&] { return plugin.makeFluid(settings); }), owner);
}

Fluids3DClient::Description Fluids3DService::describe(HaylenHandle fluid) {
    const Fluid3D& described = get(fluid);
    const Fluid3D::Options& options = described.getOptions();
    return {
        .count = static_cast<std::uint32_t>(described.getCount()),
        .maxParticles = static_cast<std::uint32_t>(options.maxParticles),
        .radius = options.radius,
        .method = core::ContractEnums::convert<Fluids3DClient::Method>(options.method, "method of a fluid"),
        .gravity = options.gravity,
        .viscosity = options.viscosity,
        .simulation = core::ContractEnums::convert<SimulationMode3D>(described.getSimulation(), "simulation of a fluid"),
    };
}

bool Fluids3DService::spawn(HaylenHandle fluid, math::Vec3 position, math::Vec3 velocity) {
    Fluid3D& poured = get(fluid);
    return graphics::DeviceCalls::run([&] { return poured.spawn(position, velocity); });
}

std::uint32_t Fluids3DService::fill(HaylenHandle fluid, math::Box3D area, math::Vec3 velocity) {
    Fluid3D& filled = get(fluid);
    return static_cast<std::uint32_t>(graphics::DeviceCalls::run([&] { return filled.fill(area, velocity); }));
}

void Fluids3DService::clear(HaylenHandle fluid) {
    get(fluid).clear();
}

void Fluids3DService::setViscosity(HaylenHandle fluid, float viscosity) {
    Fluid3D& changed = get(fluid);
    core::ContractError::asInvalidResult([&] { changed.setViscosity(viscosity); });
}

Fluid3D::Options Fluids3DService::toOptions(const Fluids3DClient::Options& given) {
    Fluid3D::Options options{
        .box = given.box,
        .radius = given.radius,
        .method = core::ContractEnums::convert<Fluid3D::Method>(given.method, "method of a fluid"),
        .simulation = core::ContractEnums::convert<EmitterConfig3D::Simulation>(given.simulation, "simulation of a fluid"),
        .iterations = graphics::DeviceCalls::toInt(given.iterations),
        .viscosity = given.viscosity,
        .friction = given.friction,
        .restitution = given.restitution,
        .gravity = given.gravity,
        .maxSpeed = given.maxSpeed,
        .maxParticles = given.maxParticles,
    };
    if (given.maxTriangles > 0) {
        options.maxTriangles = given.maxTriangles;
    }

    return options;
}

} // namespace haylen::particles3d
