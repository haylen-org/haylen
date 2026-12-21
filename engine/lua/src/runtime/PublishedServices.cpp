#include "runtime/PublishedServices.hpp"

#include <algorithm>
#include <cctype>
#include <format>

#include "haylen/core/ContractError.hpp"

namespace haylen::lua {

void PublishedServices::start(haylen::core::LifetimesClient lifetimes) {
    entries.emplace(ServicesClient::kName, lifetimes);
    entries->setLeaving([this](HaylenHandle handle) { forget(handle); });
}

HaylenHandle PublishedServices::add(std::string_view name, ServiceClient service, HaylenOwner owner) {
    checkName(name);
    const HaylenHandle handle = entries->add(service, owner);
    names[std::string(name)].push_back(handle);
    return handle;
}

void PublishedServices::remove(HaylenHandle service) {
    entries->remove(service);
}

std::optional<ServiceClient> PublishedServices::find(std::string_view name) const {
    const auto found = names.find(name);
    if (found == names.end()) {
        return std::nullopt;
    }

    return entries->find(found->second.back());
}

// A name is the id of the plugin with the interface that it offers, such as `maps.Geocoder`, which the engine never takes for itself.
void PublishedServices::checkName(std::string_view name) {
    const std::size_t dot = name.rfind('.');
    if (dot == std::string_view::npos || dot == 0 || dot + 1 == name.size() || std::isupper(static_cast<unsigned char>(name[dot + 1])) == 0) {
        throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, std::format("The service \"{}\" needs the id of its plugin with the name of what it offers, such as \"maps.Geocoder\".", name));
    }

    if (name.starts_with("haylen.")) {
        throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, std::format("The service \"{}\" takes the prefix \"haylen.\", which only the engine takes. Name it after the plugin, such as \"maps.Geocoder\".", name));
    }
}

void PublishedServices::forget(HaylenHandle handle) {
    for (auto entry = names.begin(); entry != names.end(); ++entry) {
        std::vector<HaylenHandle>& handles = entry->second;
        const auto found = std::ranges::find(handles, handle);
        if (found == handles.end()) {
            continue;
        }

        handles.erase(found);
        if (handles.empty()) {
            names.erase(entry);
        }

        return;
    }
}

} // namespace haylen::lua
