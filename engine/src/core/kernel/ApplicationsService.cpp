#include "core/kernel/ApplicationsService.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include "core/kernel/ContractApplication.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/Applications.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::core {

// A kind leaves the kinds of the kernel once it is removed or its owner ends.
ApplicationsService::ApplicationsService(Applications& target, const LifetimesService& owners) : applications(target), lifetimes(owners), entries([](Connection added) { added.disconnect(); }) {}

HaylenHandle ApplicationsService::add(const ApplicationsClient::Description& description, ApplicationClient application, HaylenOwner owner) {
    if (!application.isPresent()) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The kind \"{}\" of apps needs the object of its application.", description.kind));
    }

    const Lifetime lifetime = lifetimes.toLifetime(owner);
    try {
        std::string entry = io::Path::normalize(description.entry);
        const std::string_view folder = io::Path::directory(entry);
        if (!folder.starts_with(io::Path::kSourceDirectory) || !folder.substr(io::Path::kSourceDirectory.size()).starts_with('/')) {
            throw std::invalid_argument(std::format("The kind \"{}\" of apps needs the path of the entry of its apps in a folder inside \"source\" of their package, such as \"source/{}/main.{}\".", description.kind, description.kind, description.kind));
        }

        const std::string_view code = description.code;
        if (!code.empty() && (!io::Path::isSuffix(code) || code == io::Path::extension(entry))) {
            throw std::invalid_argument(std::format("The kind \"{}\" of apps names the code \"{}\" of its compiler, which needs to be a suffix of letters and digits after a dot, such as \".{}c\", other than the suffix of the entry.", description.kind, code, description.kind));
        }

        // clang-format off
        Connection added = applications.add(std::string(description.kind), [application, entry = std::move(entry), compiled = std::string(code)] {
            return std::make_unique<ContractApplication>(application, entry, compiled);
        }, Lifetime());
        // clang-format on
        return entries.add(std::move(added), lifetime);
    } catch (const std::invalid_argument& failure) {
        throw ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void ApplicationsService::remove(HaylenHandle application) {
    entries.remove(application, std::format("The kind {} of apps", application));
}

} // namespace haylen::core
