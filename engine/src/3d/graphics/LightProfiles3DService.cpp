#include "3d/graphics/LightProfiles3DService.hpp"

#include <format>
#include <span>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractViews.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::graphics3d {

using lighting3d::LightProfile3D;

const LightProfile3D& LightProfiles3DService::get(HaylenHandle profile) const {
    const std::shared_ptr<LightProfile3D>* const found = profiles.find(profile);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The light profile {} was released or its owner ended.", profile));
    }

    return **found;
}

HaylenHandle LightProfiles3DService::create(HaylenOwner owner, const lighting3d::LightProfiles3DClient::Options& options) {
    const std::span<const float> samples = core::ContractViews::getFloats(options.samples, "The shares of a light profile");
    // clang-format off
    return add(core::ContractError::asInvalidResult([&] { return LightProfile3D::fromSamples(options.peakIntensity, {samples.begin(), samples.end()}); }), owner);
    // clang-format on
}

HaylenHandle LightProfiles3DService::read(HaylenOwner owner, std::string_view text, std::string_view name) {
    // clang-format off
    return add(core::ContractError::asInvalidResult([&] { return LightProfile3D::fromIes(text, name); }), owner);
    // clang-format on
}

HaylenInstance LightProfiles3DService::getInstance(HaylenHandle profile) {
    static_cast<void>(get(profile));
    return {.type = engine->getTypes().get<LightProfile3D>().getId(), .pointer = profiles.find(profile)->get()};
}

HaylenHandle LightProfiles3DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    if (instance.pointer == nullptr || instance.type != engine->getTypes().get<LightProfile3D>().getId()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no light profile. Hand over an object of the registered type \"LightProfile3D\".");
    }

    return add(*static_cast<const LightProfile3D*>(instance.pointer), owner);
}

void LightProfiles3DService::release(HaylenHandle profile) {
    profiles.remove(profile, std::format("The light profile {}", profile));
}

HaylenHandle LightProfiles3DService::add(const LightProfile3D& profile, HaylenOwner owner) {
    return profiles.add(std::make_shared<LightProfile3D>(profile), engine->getKernel().getLifetimes().toLifetime(owner));
}

} // namespace haylen::graphics3d
