#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/TypeRegistry.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/KindDescriptor.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/tools/PropertyEditors.hpp"

namespace haylen::ui {

// Holds the kinds of nodes that trees name, each with the description of its properties, parts, states and events, and creates their nodes, so a kind nobody registered is refused by name rather than drawn as nothing. Registering a kind registers its C++ type and its events in the type registry of the engine, where the inspector and tweens find its properties.
class ComponentRegistry final {
  public:
    explicit ComponentRegistry(core::TypeRegistry& typeRegistry);

    ComponentRegistry(const ComponentRegistry&) = delete;
    ComponentRegistry& operator=(const ComponentRegistry&) = delete;

    // Registers the kind of the given name, such as `slider`, whose class `T` describes it with its static method `describe(KindBuilder<T>&)`.
    template <typename T> void add(std::string kind) {
        auto descriptor = std::make_unique<KindDescriptor>(checkName(kind), common.get());
        descriptor->parts = common->parts;
        KindBuilder<T> builder(*descriptor, types);
        T::describe(builder);
        descriptor->type = &types.add(builder.take());
        Entry entry{.descriptor = std::move(descriptor), .create = &createNode<T>};
        kinds.emplace(std::move(kind), std::move(entry));
    }

    [[nodiscard]] std::unique_ptr<Component> create(std::string_view kind) const;
    [[nodiscard]] bool contains(std::string_view kind) const;
    [[nodiscard]] std::vector<std::string> getKinds() const;

    // The description of a kind, or null for a kind nobody registered.
    [[nodiscard]] const KindDescriptor* findKind(std::string_view kind) const;

    // The description of what every kind shares.
    [[nodiscard]] const KindDescriptor& getCommon() const noexcept {
        return *common;
    }
    [[nodiscard]] const core::TypeRegistry& getTypes() const noexcept {
        return types;
    }

    // The editors that tools, such as the inspector, show the values of properties with, which plugins add to.
    [[nodiscard]] PropertyEditors& getPropertyEditors() noexcept {
        return propertyEditors;
    }
    [[nodiscard]] const PropertyEditors& getPropertyEditors() const noexcept {
        return propertyEditors;
    }

    // Gives the revision to every kind whose nodes read a token that the change of theme changes, or whose component style changed, so their nodes resolve their styles and record their paint again.
    void changeTheme(const Theme::Changes& changes, std::uint64_t revision);

  private:
    struct Entry {
        std::unique_ptr<KindDescriptor> descriptor;
        std::unique_ptr<Component> (*create)() = nullptr;
    };

    template <typename T> [[nodiscard]] static std::unique_ptr<Component> createNode() {
        return std::make_unique<T>();
    }

    [[nodiscard]] const std::string& checkName(const std::string& kind) const;

    core::TypeRegistry& types;
    std::unique_ptr<KindDescriptor> common;
    std::map<std::string, Entry, std::less<>> kinds;
    PropertyEditors propertyEditors;
};

} // namespace haylen::ui
