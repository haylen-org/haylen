#pragma once

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Backend2D.hpp"

namespace haylen::physics2d {

// The backends that can simulate the 2D worlds of the app by name, and the one that new worlds take: the backend that `choose` or `select` names, or the first backend added while none is named.
class BackendRegistry2D final {
  public:
    // Throws `std::invalid_argument` when a backend of the same name is registered already.
    void add(std::unique_ptr<Backend2D> backend);

    // Names the backend that new worlds take once it is added, such as the one that `physics2d.backend` of `haylen.json` names before the plugin that adds it starts.
    void choose(std::string name);

    // Throws `std::invalid_argument` with the names of the registered backends when none has the name.
    void select(std::string_view name);

    // Removes the backend of the name, which the worlds that it simulates must not outlive. A removed backend that new worlds took stays named, so they take no other backend in its place. Throws `std::invalid_argument` with the names of the registered backends when none has the name.
    void remove(std::string_view name);

    [[nodiscard]] Backend2D& get(std::string_view name) const;

    // Throws `std::logic_error` when no backend is registered, and `std::invalid_argument` with the names of the registered backends when the named one is not among them.
    [[nodiscard]] Backend2D& getSelected() const;

    [[nodiscard]] bool contains(std::string_view name) const;
    [[nodiscard]] std::vector<std::string> getNames() const;

  private:
    // The names of the registered backends in quotes, joined by commas.
    [[nodiscard]] std::string listNames() const;

    std::map<std::string, std::unique_ptr<Backend2D>, std::less<>> backends;
    std::string chosen;
    Backend2D* selected = nullptr;
};

} // namespace haylen::physics2d
