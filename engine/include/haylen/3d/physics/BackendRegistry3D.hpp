#pragma once

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Backend3D.hpp"

namespace haylen::physics3d {

// The backends that can simulate the 3D worlds of the app by name, and the one that new worlds take: the backend that `choose` or `select` names, or the first backend added while none is named.
class BackendRegistry3D final {
  public:
    // Throws `std::invalid_argument` when a backend of the same name is registered already.
    void add(std::shared_ptr<Backend3D> backend);

    // Names the backend that new worlds take once it is added, such as the one that `physics3d.backend` of `haylen.json` names before the plugin that adds it starts.
    void choose(std::string name);

    // Throws `std::invalid_argument` with the names of the registered backends when none has the name.
    void select(std::string_view name);

    // Removes the backend of the name, which the worlds that it simulates must not outlive. A removed backend that new worlds took stays named, so they take no other backend in its place. Throws `std::invalid_argument` with the names of the registered backends when none has the name.
    void remove(std::string_view name);

    [[nodiscard]] Backend3D& get(std::string_view name) const;

    // Throws `std::logic_error` when no backend is registered, and `std::invalid_argument` with the names of the registered backends when the named one is not among them.
    [[nodiscard]] Backend3D& getSelected() const;

    [[nodiscard]] bool contains(std::string_view name) const;
    [[nodiscard]] std::vector<std::string> getNames() const;

  private:
    // The names of the registered backends in quotes, joined by commas.
    [[nodiscard]] std::string listNames() const;

    std::map<std::string, std::shared_ptr<Backend3D>, std::less<>> backends;
    std::string chosen;
    Backend3D* selected = nullptr;
};

} // namespace haylen::physics3d
