#include "ui/LanguageProvidersService.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/ui/LanguageProviders.hpp"
#include "haylen/ui/Ui.hpp"
#include "ui/ContractLanguageProvider.hpp"

namespace haylen::ui {

HaylenHandle LanguageProvidersService::add(std::string_view language, LanguageProviderClient provider, const LanguageProviderClient::Capabilities& capabilities, HaylenOwner owner) {
    if (!provider.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The language provider of \"{}\" needs the object that answers its requests.", language));
    }

    if (capabilities.services.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The language provider of \"{}\" offers no service. Name at least one in its capabilities.", language));
    }

    try {
        auto adapter = std::make_shared<ContractLanguageProvider>(provider, capabilities);
        core::Connection connection = ui.getLanguageProviders().add(std::string(language), std::move(adapter), engine->getKernel().getLifetimes().toLifetime(owner));
        return handles.add(std::move(connection));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void LanguageProvidersService::remove(HaylenHandle provider) {
    handles.remove(provider, std::format("The language provider {} of the UI", provider));
}

} // namespace haylen::ui
