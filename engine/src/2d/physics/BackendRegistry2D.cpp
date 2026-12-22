#include "haylen/2d/physics/BackendRegistry2D.hpp"

#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::physics2d {

void BackendRegistry2D::add(std::unique_ptr<Backend2D> backend) {
    const std::string name(backend->getName());
    if (backends.contains(name)) {
        throw std::invalid_argument(std::format("A 2D physics backend named \"{}\" is registered already.", name));
    }

    Backend2D& added = *backends.emplace(name, std::move(backend)).first->second;
    if (name == chosen || (selected == nullptr && chosen.empty())) {
        selected = &added;
    }
}

void BackendRegistry2D::choose(std::string name) {
    const auto found = backends.find(name);
    selected = found == backends.end() ? nullptr : found->second.get();
    chosen = std::move(name);
}

void BackendRegistry2D::select(std::string_view name) {
    selected = &get(name);
    chosen = name;
}

void BackendRegistry2D::remove(std::string_view name) {
    Backend2D& removed = get(name);
    if (selected == &removed) {
        selected = nullptr;
        chosen = name;
    }

    backends.erase(backends.find(name));
}

Backend2D& BackendRegistry2D::get(std::string_view name) const {
    const auto found = backends.find(name);
    if (found == backends.end()) {
        throw std::invalid_argument(std::format("No 2D physics backend is named \"{}\". The registered backends are {}.", name, listNames()));
    }

    return *found->second;
}

Backend2D& BackendRegistry2D::getSelected() const {
    if (selected != nullptr) {
        return *selected;
    }

    if (chosen.empty()) {
        throw std::invalid_argument("No 2D physics backend runs, so no 2D world can start. Take \"haylen.physics2d.box2d\" out of \"engine.remove\" in \"haylen.json\", or add a plugin with a backend of its own.");
    }

    throw std::invalid_argument(std::format("The 2D physics backend \"{}\" that new worlds take is not registered. The registered backends are {}.", chosen, listNames()));
}

bool BackendRegistry2D::contains(std::string_view name) const {
    return backends.find(name) != backends.end();
}

std::string BackendRegistry2D::listNames() const {
    std::string names;
    for (const auto& [known, backend] : backends) {
        names += names.empty() ? std::format("\"{}\"", known) : std::format(", \"{}\"", known);
    }

    return names;
}

std::vector<std::string> BackendRegistry2D::getNames() const {
    std::vector<std::string> names;
    names.reserve(backends.size());
    for (const auto& [name, backend] : backends) {
        names.push_back(name);
    }

    return names;
}

} // namespace haylen::physics2d
