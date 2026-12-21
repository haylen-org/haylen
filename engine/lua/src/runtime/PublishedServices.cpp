#include "runtime/PublishedServices.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractError.hpp"

namespace haylen::lua {

void PublishedServices::start(haylen::core::LifetimesClient lifetimes) {
    entries.emplace(ServicesClient::kName, lifetimes);
    entries->setLeaving([this](HaylenHandle handle) { forget(handle, 0); });
}

HaylenHandle PublishedServices::add(std::string_view name, ServiceClient service, HaylenOwner owner) {
    checkName(name);
    const HaylenHandle handle = entries->add(service, owner);
    names[std::string(name)].push_back({.service = handle, .key = 0, .table = {}});
    return handle;
}

void PublishedServices::remove(HaylenHandle service) {
    entries->remove(service);
}

std::uint64_t PublishedServices::addTable(std::string_view name, Reference table) {
    try {
        checkName(name);
    } catch (const haylen::core::ContractError& error) {
        throw std::invalid_argument(error.what());
    }

    const std::uint64_t key = nextKey++;
    names[std::string(name)].push_back({.service = 0, .key = key, .table = std::move(table)});
    return key;
}

void PublishedServices::removeTable(std::uint64_t key) {
    forget(0, key);
}

std::optional<PublishedServices::Published> PublishedServices::find(std::string_view name) const {
    const auto found = names.find(name);
    if (found == names.end()) {
        return std::nullopt;
    }

    const Entry& last = found->second.back();
    if (last.service == 0) {
        return Published{.service = std::nullopt, .table = &last.table};
    }

    return Published{.service = entries->find(last.service), .table = nullptr};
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

// An object leaves by its handle and a table by its key.
void PublishedServices::forget(HaylenHandle handle, std::uint64_t key) {
    for (auto name = names.begin(); name != names.end(); ++name) {
        std::vector<Entry>& published = name->second;
        const auto found = std::ranges::find_if(published, [handle, key](const Entry& entry) { return handle != 0 ? entry.service == handle : entry.key == key; });
        if (found == published.end()) {
            continue;
        }

        published.erase(found);
        if (published.empty()) {
            names.erase(name);
        }

        return;
    }
}

} // namespace haylen::lua
