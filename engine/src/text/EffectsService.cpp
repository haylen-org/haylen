#include "text/EffectsService.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/text/Effect.hpp"
#include "haylen/text/RichTextRegistry.hpp"
#include "text/ContractEffect.hpp"

namespace haylen::text {

HaylenHandle EffectsService::add(std::string_view name, EffectClient effect, HaylenOwner owner) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    try {
        const auto shared = std::make_shared<ContractEffect>(effect);
        return handles.add(registry->addEffect(std::string(name), [shared](const Effect::Run& run, const Effect::Parameters& parameters) { shared->apply(run, parameters); }, lifetime));
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void EffectsService::remove(HaylenHandle effect) {
    handles.remove(effect, std::format("The text effect {}", effect));
}

} // namespace haylen::text
