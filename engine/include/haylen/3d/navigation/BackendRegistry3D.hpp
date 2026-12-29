#pragma once

#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/navigation/Backend3D.hpp"

namespace haylen::navigation3d {

// The backends that can bake the navigation meshes of 3D of the app by name, and the one that new meshes take: the backend that `choose` or `select` names, or the first backend added while none is named. Any thread reads it, since the `.navmesh3d` files of the app decode on workers, and a backend that a reader got stays alive while the reader holds it.
class BackendRegistry3D final {
  public:
    // Throws `std::invalid_argument` when a backend of the same name is registered already.
    void add(std::shared_ptr<Backend3D> backend);

    // Names the backend that new meshes take once it is added, such as the one that `navigation3d.backend` of `haylen.json` names before the plugin that adds it starts.
    void choose(std::string name);

    // Throws `std::invalid_argument` with the names of the registered backends when none has the name.
    void select(std::string_view name);

    // Removes the backend of the name. The meshes that it baked keep working, since each one holds what its backend made for it. A removed backend that new meshes took stays named, so they take no other backend in its place. Throws `std::invalid_argument` with the names of the registered backends when none has the name.
    void remove(std::string_view name);

    [[nodiscard]] std::shared_ptr<Backend3D> get(std::string_view name) const;

    // Throws `std::invalid_argument` when no backend is registered or when the named one is not among them, with the names of the registered backends.
    [[nodiscard]] std::shared_ptr<Backend3D> getSelected() const;

    [[nodiscard]] bool contains(std::string_view name) const;
    [[nodiscard]] std::vector<std::string> getNames() const;

  private:
    [[nodiscard]] std::shared_ptr<Backend3D> find(std::string_view name) const;

    // The names of the registered backends in quotes, joined by commas.
    [[nodiscard]] std::string listNames() const;

    mutable std::mutex mutex;
    std::map<std::string, std::shared_ptr<Backend3D>, std::less<>> backends;
    std::string chosen;
    std::shared_ptr<Backend3D> selected;
};

} // namespace haylen::navigation3d
