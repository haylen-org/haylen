#include "haylen/3d/physics/BackendRegistry.hpp"

#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::physics3d {

void BackendRegistry::add(std::unique_ptr<Backend> backend) {
    const std::string name(backend->getName());
    if (backends.contains(name)) {
        throw std::invalid_argument(std::format("A 3D physics backend named \"{}\" is registered already.", name));
    }

    Backend& added = *backends.emplace(name, std::move(backend)).first->second;
    if (name == chosen || (selected == nullptr && chosen.empty())) {
        selected = &added;
    }
}

void BackendRegistry::choose(std::string name) {
    const auto found = backends.find(name);
    selected = found == backends.end() ? nullptr : found->second.get();
    chosen = std::move(name);
}

void BackendRegistry::select(std::string_view name) {
    selected = &get(name);
    chosen = name;
}

void BackendRegistry::remove(std::string_view name) {
    Backend& removed = get(name);
    if (selected == &removed) {
        selected = nullptr;
        chosen = name;
    }

    backends.erase(backends.find(name));
}

Backend& BackendRegistry::get(std::string_view name) const {
    const auto found = backends.find(name);
    if (found == backends.end()) {
        throw std::invalid_argument(std::format("No 3D physics backend is named \"{}\". The registered backends are {}.", name, listNames()));
    }

    return *found->second;
}

Backend& BackendRegistry::getSelected() const {
    if (selected != nullptr) {
        return *selected;
    }

    if (chosen.empty()) {
        throw std::invalid_argument("No 3D physics backend runs, so no 3D world can start. Take \"haylen.physics3d.jolt\" out of \"engine.remove\" in \"haylen.json\", or add a plugin with a backend of its own.");
    }

    throw std::invalid_argument(std::format("The 3D physics backend \"{}\" that new worlds take is not registered. The registered backends are {}.", chosen, listNames()));
}

bool BackendRegistry::contains(std::string_view name) const {
    return backends.find(name) != backends.end();
}

std::string BackendRegistry::listNames() const {
    std::string names;
    for (const auto& [known, backend] : backends) {
        names += names.empty() ? std::format("\"{}\"", known) : std::format(", \"{}\"", known);
    }

    return names;
}

std::vector<std::string> BackendRegistry::getNames() const {
    std::vector<std::string> names;
    names.reserve(backends.size());
    for (const auto& [name, backend] : backends) {
        names.push_back(name);
    }

    return names;
}

} // namespace haylen::physics3d
