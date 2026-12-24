#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::animation {

// The kinds of skeleton modifiers by name, which the registries of 2D and of 3D, `animation2d::SkeletonModifiers2D` and `animation3d::SkeletonModifiers3D`, keep for the modifiers of their dimension. Each kind is a function that makes a modifier from a description, and the registry that holds the kinds knows the type behind the pointer it makes.
class ModifierKinds final {
  public:
    using Factory = std::function<std::shared_ptr<void>(const core::JsonReader& description)>;

    // Adds a kind under a name, until the connection or its owner ends. Throws `std::invalid_argument` for an empty name, a name that a kind holds already and no function.
    core::Connection add(std::string name, Factory factory, core::Lifetime owner);

    // Makes a modifier of the kind that the `kind` of the description names. Throws `std::invalid_argument` with a sentence that names the kinds for a kind that nothing added, and as the kind throws.
    [[nodiscard]] std::shared_ptr<void> make(const core::JsonReader& description) const;

    [[nodiscard]] bool has(std::string_view name) const;

    // The names of the kinds in the order of their names.
    [[nodiscard]] std::vector<std::string> getNames() const;

  private:
    // A kind that its connection or its owner ends, whose function goes as it ends, so what it holds, such as a Lua function, leaves with it.
    struct Entry final : core::Connection::Link {
        std::string name;
        Factory factory;
        core::Lifetime owner;
        std::shared_ptr<Entry> previous;
        bool connected = true;
        bool blocked = false;

        Entry(std::string kind, Factory value, core::Lifetime lifetime);

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override;
        void setBlocked(bool value) override;
        [[nodiscard]] bool isBlocked() const noexcept override;
    };

    // A sentence with the names of the kinds in quotes, or one that says that there is none.
    [[nodiscard]] std::string describe() const;

    // The kind of the name while it is connected, or null.
    [[nodiscard]] std::shared_ptr<const Entry> find(std::string_view name) const;

    std::map<std::string, std::shared_ptr<Entry>, std::less<>> kinds;
};

} // namespace haylen::animation
