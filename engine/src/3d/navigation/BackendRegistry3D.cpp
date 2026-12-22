#include "haylen/3d/navigation/BackendRegistry3D.hpp"

#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::navigation3d {

void BackendRegistry3D::add(std::shared_ptr<Backend3D> backend) {
    const std::scoped_lock lock(mutex);
    const std::string name(backend->getName());
    if (backends.contains(name)) {
        throw std::invalid_argument(std::format("A 3D navigation backend named \"{}\" is registered already.", name));
    }

    if (name == chosen || (selected == nullptr && chosen.empty())) {
        selected = backend;
    }
    backends.emplace(name, std::move(backend));
}

void BackendRegistry3D::choose(std::string name) {
    const std::scoped_lock lock(mutex);
    selected = find(name);
    chosen = std::move(name);
}

void BackendRegistry3D::select(std::string_view name) {
    const std::scoped_lock lock(mutex);
    std::shared_ptr<Backend3D> found = find(name);
    if (found == nullptr) {
        throw std::invalid_argument(std::format("No 3D navigation backend is named \"{}\". The registered backends are {}.", name, listNames()));
    }

    selected = std::move(found);
    chosen = name;
}

void BackendRegistry3D::remove(std::string_view name) {
    const std::scoped_lock lock(mutex);
    const auto found = backends.find(name);
    if (found == backends.end()) {
        throw std::invalid_argument(std::format("No 3D navigation backend is named \"{}\". The registered backends are {}.", name, listNames()));
    }

    if (selected == found->second) {
        selected = nullptr;
        chosen = name;
    }
    backends.erase(found);
}

std::shared_ptr<Backend3D> BackendRegistry3D::get(std::string_view name) const {
    const std::scoped_lock lock(mutex);
    std::shared_ptr<Backend3D> found = find(name);
    if (found == nullptr) {
        throw std::invalid_argument(std::format("No 3D navigation backend is named \"{}\". The registered backends are {}.", name, listNames()));
    }

    return found;
}

std::shared_ptr<Backend3D> BackendRegistry3D::getSelected() const {
    const std::scoped_lock lock(mutex);
    if (selected != nullptr) {
        return selected;
    }

    if (backends.empty()) {
        throw std::invalid_argument("No 3D navigation backend runs, so no 3D navigation mesh can bake. Take \"haylen.navigation3d.recast\" out of \"engine.remove\" in \"haylen.json\", or add a plugin with a backend of its own.");
    }

    throw std::invalid_argument(std::format("The 3D navigation backend \"{}\" that new navigation meshes take is not registered. The registered backends are {}.", chosen, listNames()));
}

bool BackendRegistry3D::contains(std::string_view name) const {
    const std::scoped_lock lock(mutex);
    return backends.contains(name);
}

std::vector<std::string> BackendRegistry3D::getNames() const {
    const std::scoped_lock lock(mutex);
    std::vector<std::string> names;
    names.reserve(backends.size());
    for (const auto& [name, backend] : backends) {
        names.push_back(name);
    }

    return names;
}

std::shared_ptr<Backend3D> BackendRegistry3D::find(std::string_view name) const {
    const auto found = backends.find(name);
    return found != backends.end() ? found->second : nullptr;
}

std::string BackendRegistry3D::listNames() const {
    std::string names;
    for (const auto& [known, backend] : backends) {
        names += names.empty() ? std::format("\"{}\"", known) : std::format(", \"{}\"", known);
    }

    return names;
}

} // namespace haylen::navigation3d
