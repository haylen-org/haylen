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
    if (selected == nullptr) {
        selected = &added;
    }
}

void BackendRegistry2D::select(std::string_view name) {
    selected = &get(name);
}

Backend2D& BackendRegistry2D::get(std::string_view name) const {
    const auto found = backends.find(name);
    if (found == backends.end()) {
        std::string names;
        for (const auto& [known, backend] : backends) {
            names += names.empty() ? std::format("\"{}\"", known) : std::format(", \"{}\"", known);
        }

        throw std::invalid_argument(std::format("No 2D physics backend is named \"{}\". The registered backends are {}.", name, names));
    }

    return *found->second;
}

Backend2D& BackendRegistry2D::getSelected() const {
    if (selected == nullptr) {
        throw std::logic_error("No 2D physics backend is registered.");
    }

    return *selected;
}

bool BackendRegistry2D::contains(std::string_view name) const {
    return backends.find(name) != backends.end();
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
