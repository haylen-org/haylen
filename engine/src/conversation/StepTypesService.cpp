#include "conversation/StepTypesService.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "core/VariantJson.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/conversation/Extensions.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::conversation {

HaylenHandle StepTypesService::add(std::string_view key, StepTypeClient type, HaylenOwner owner) {
    if (!type.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The kind of step \"{}\" of conversations needs the object that implements it.", key));
    }

    // clang-format off
    Extensions::StepType runner = [type](const core::Json& arguments, const core::Json& variables) {
        return core::VariantJson::toJson(type.run(core::VariantJson::fromJson(arguments), core::VariantJson::fromJson(variables)));
    };
    // clang-format on

    core::Connection connection;
    try {
        connection = extensions.addStepType(key, std::move(runner), lifetimes->toLifetime(owner));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    std::erase_if(added, [](const auto& entry) { return !entry.second.isConnected(); });
    const HaylenHandle handle = next++;
    added.emplace(handle, std::move(connection));
    return handle;
}

void StepTypesService::remove(HaylenHandle type) {
    const auto found = added.find(type);
    if (found == added.end() || !found->second.isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The kind of step {} of conversations was removed or its owner ended.", type));
    }

    found->second.disconnect();
    added.erase(found);
}

} // namespace haylen::conversation
