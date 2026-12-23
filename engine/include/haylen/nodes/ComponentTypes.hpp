#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/nodes/ComponentType.hpp"

namespace haylen::nodes {

// The component types that apps find by name, such as from Lua or a saved scene. The nodes plugin holds the registry of the engine, where the built-in types and the types of plugins register.
class ComponentTypes final {
  public:
    // Registers a type. Throws `std::invalid_argument` for a type without a name or with the name of a registered type.
    void add(std::shared_ptr<const ComponentType> type);

    // Takes the type out of the registry, or does nothing for a type it lacks. The trees keep their components of it until they remove them.
    void remove(const ComponentType& type);

    // Returns the type with the name, or null.
    [[nodiscard]] std::shared_ptr<const ComponentType> find(std::string_view name) const;

    // The message that refuses a name that a registered type has.
    [[nodiscard]] static std::string describeTaken(std::string_view name);

    [[nodiscard]] const std::vector<std::shared_ptr<const ComponentType>>& getTypes() const noexcept {
        return types;
    }

  private:
    std::vector<std::shared_ptr<const ComponentType>> types;
};

} // namespace haylen::nodes
