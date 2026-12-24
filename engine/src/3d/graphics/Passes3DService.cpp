#include "3d/graphics/Passes3DService.hpp"

#include <format>
#include <stdexcept>
#include <string>

#include "3d/graphics/Materials3DService.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::graphics3d {

HaylenHandle Passes3DService::add(std::string_view name, const Passes3DClient::Options& options, HaylenOwner owner) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    const Renderer3D::PassOptions pass{.material = materials.get(options.material), .point = core::ContractEnums::convert<Renderer3D::PassOptions::Point>(options.point, "point"), .layers = options.layers, .tags = Materials3DService::readTags(options.tags)};
    try {
        core::Connection connection = renderer.addPass(std::string(name), pass);
        return passes.add(std::move(connection), lifetime);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void Passes3DService::remove(HaylenHandle pass) {
    passes.remove(pass, std::format("The pass {} of 3D", pass));
}

} // namespace haylen::graphics3d
