#include "3d/graphics/LightProbes3DService.hpp"

#include <array>
#include <format>
#include <span>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractViews.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/DeviceCalls.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodeKeys.hpp"

namespace haylen::graphics3d {

using lighting3d::LightProbeGrid3D;
using lighting3d::LightProbes3D;

HaylenHandle LightProbes3DService::create(HaylenOwner owner, const lighting3d::LightProbes3DClient::Options& options) {
    const std::span<const float> harmonics = core::ContractViews::getFloats(options.harmonics, "The light of the probes");
    // clang-format off
    const LightProbes3D light = core::ContractError::asInvalidResult([&] {
        const std::array<int, 3> counts{graphics::DeviceCalls::toInt(options.countX), graphics::DeviceCalls::toInt(options.countY), graphics::DeviceCalls::toInt(options.countZ)};
        LightProbes3D::checkCounts(counts);
        LightProbes3D::Options made{.counts = counts, .harmonics = lighting3d::LightHarmonics3D::read(harmonics)};
        if (options.weights != nullptr) {
            const std::span<const float> weights = core::ContractViews::getFloats(options.weights, "The weights of the probes");
            made.weights.assign(weights.begin(), weights.end());
        }

        return LightProbes3D(std::move(made));
    });
    // clang-format on
    return add(light, owner);
}

void LightProbes3DService::setOfComponent(HaylenHandle light, std::uint64_t tree, std::uint64_t node) {
    const nodes::Component component = nodes::NodeKeys::requireComponent(*engine, tree, node, plugin.getLightProbeGridType());
    LightProbeGrid3D grid = plugin.getLightProbeGrid(component);
    grid.probes.reset();
    if (light != 0) {
        grid.probes = *find(light);
    }

    core::ContractError::asInvalidResult([&] { plugin.setLightProbeGrid(component, grid); });
}

HaylenHandle LightProbes3DService::getOfComponent(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) {
    const LightProbeGrid3D grid = plugin.getLightProbeGrid(nodes::NodeKeys::requireComponent(*engine, tree, node, plugin.getLightProbeGridType()));
    if (!grid.probes) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The grid of light probes of the node {} holds no baked light, since the renderer captures it.", node));
    }

    return add(*grid.probes, owner);
}

HaylenInstance LightProbes3DService::getInstance(HaylenHandle light) {
    return {.type = engine->getTypes().get<LightProbes3D>().getId(), .pointer = find(light).get()};
}

HaylenHandle LightProbes3DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    if (instance.pointer == nullptr || instance.type != engine->getTypes().get<LightProbes3D>().getId()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no light of probes. Hand over an object of the registered type \"LightProbes3D\".");
    }

    return add(*static_cast<const LightProbes3D*>(instance.pointer), owner);
}

void LightProbes3DService::release(HaylenHandle light) {
    probes.remove(light, std::format("The light of probes {}", light));
}

HaylenHandle LightProbes3DService::add(const LightProbes3D& light, HaylenOwner owner) {
    return probes.add(std::make_shared<LightProbes3D>(light), engine->getKernel().getLifetimes().toLifetime(owner));
}

const std::shared_ptr<LightProbes3D>& LightProbes3DService::find(HaylenHandle light) const {
    const std::shared_ptr<LightProbes3D>* const found = probes.find(light);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The light of probes {} was released or its owner ended.", light));
    }

    return *found;
}

} // namespace haylen::graphics3d
