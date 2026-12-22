#include "3d/graphics/ToneMappings3DService.hpp"

#include <format>
#include <stdexcept>
#include <string>

#include "3d/graphics/ContractShader3D.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::graphics3d {

HaylenHandle ToneMappings3DService::add(std::string_view name, std::span<const std::byte> shader, HaylenOwner owner) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    try {
        core::Connection connection = renderer.addToneMapping(std::string(name), ContractShader3D::parse(shader, name));
        return toneMappings.add(std::move(connection), lifetime);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void ToneMappings3DService::remove(HaylenHandle toneMapping) {
    toneMappings.remove(toneMapping, std::format("The tone mapping {} of 3D", toneMapping));
}

} // namespace haylen::graphics3d
