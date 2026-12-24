#include "runtime/AutoloadsService.hpp"

#include <algorithm>
#include <exception>
#include <format>
#include <string_view>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "runtime/Autoloads.hpp"

namespace haylen::lua {

AutoloadsService::AutoloadsService(Autoloads& target) : autoloads(target) {}

void AutoloadsService::start(haylen::core::LifetimesClient lifetimes, haylen::core::Engine& owner) {
    engine = &owner;
    registry.emplace(AutoloadsClient::kName, lifetimes);
    registry->setLeaving([this](HaylenHandle handle) { forget(handle); });
}

void AutoloadsService::begin(lua_State* L) {
    state = L;
    std::vector<HaylenHandle> loading;
    for (const Entry& entry : entries) {
        loading.push_back(entry.handle);
    }

    for (const HaylenHandle handle : loading) {
        load(handle);
    }
}

void AutoloadsService::end() noexcept {
    state = nullptr;
}

HaylenHandle AutoloadsService::add(AutoloadClient autoload, HaylenOwner owner) {
    const std::string module(autoload.getModule());
    if (module.empty()) {
        throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "An autoload of a plugin needs the name of its Lua module, such as \"analytics\".");
    }

    const HaylenHandle handle = registry->add(autoload, owner);
    entries.push_back({.handle = handle, .name = Autoloads::getName(module), .module = module});
    if (state == nullptr) {
        return handle;
    }

    try {
        load(handle);
    } catch (const std::exception& error) {
        registry->remove(handle);
        throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, std::format("The autoload \"{}\" of a plugin did not load: {}", module, haylen::core::ExceptionText::describe(error)));
    }

    return handle;
}

void AutoloadsService::remove(HaylenHandle autoload) {
    registry->remove(autoload);
}

// The module of an autoload may add or remove other autoloads as it loads, so the entry is found again after it loaded.
void AutoloadsService::load(HaylenHandle handle) {
    const auto found = std::ranges::find(entries, handle, &Entry::handle);
    if (found == entries.end()) {
        return;
    }

    const std::string name = found->name;
    const std::string module = found->module;
    autoloads.add(state, name, module);

    const auto loaded = std::ranges::find(entries, handle, &Entry::handle);
    if (loaded != entries.end()) {
        loaded->loaded = true;
    }
}

// An autoload that leaves stops while the app runs, and the app stops the rest as it stops.
void AutoloadsService::forget(HaylenHandle handle) {
    const auto found = std::ranges::find(entries, handle, &Entry::handle);
    if (found == entries.end()) {
        return;
    }

    const std::string name = found->name;
    const bool loaded = found->loaded;
    entries.erase(found);
    if (state != nullptr && loaded) {
        autoloads.remove(*engine, name);
    }
}

} // namespace haylen::lua
