#include "conversation/FunctionsService.hpp"

#include <format>
#include <span>
#include <stdexcept>
#include <utility>

#include "core/VariantJson.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/conversation/Extensions.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::conversation {

// The function of a plugin receives the arguments of a call as a list and answers a value of the contract.
HaylenHandle FunctionsService::add(std::string_view name, FunctionClient function, HaylenOwner owner) {
    if (!function.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The function \"{}\" of conversations needs the object that implements it.", name));
    }

    // clang-format off
    Extensions::Function answer = [function](std::span<const core::Json> arguments) {
        core::Json list = core::Json::array();
        for (const core::Json& argument : arguments) {
            list.push_back(argument);
        }

        return core::VariantJson::toJson(function.call(core::VariantJson::fromJson(list)));
    };
    // clang-format on

    core::Connection connection;
    try {
        connection = extensions.addFunction(name, std::move(answer), lifetimes->toLifetime(owner));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    std::erase_if(added, [](const auto& entry) { return !entry.second.isConnected(); });
    const HaylenHandle handle = next++;
    added.emplace(handle, std::move(connection));
    return handle;
}

void FunctionsService::remove(HaylenHandle function) {
    const auto found = added.find(function);
    if (found == added.end() || !found->second.isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The function {} of conversations was removed or its owner ended.", function));
    }

    found->second.disconnect();
    added.erase(found);
}

} // namespace haylen::conversation
