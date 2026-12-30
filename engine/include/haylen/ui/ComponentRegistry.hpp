#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/BuiltInName.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/NamedEntries.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/KindDescriptor.hpp"
#include "haylen/ui/RegisteredKind.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/style/StyleProperty.hpp"
#include "haylen/ui/tools/FilePreviews.hpp"
#include "haylen/ui/tools/PropertyEditors.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::ui {

// Holds the kinds of nodes that trees name, each with the description of its properties, parts, states and events, and creates their nodes, so a kind nobody registered is refused by name rather than drawn as nothing. A kind that a plugin or a script adds answers its name before a kind of the engine, and the full name of `core::BuiltInName`, such as `haylen.slider`, always means the kind of the engine or the one that replaces it, so a name that the engine takes later breaks no app and the trees of the engine never meet a kind of an app. Registering a kind of C++ registers its C++ type and its events in the type registry of the engine, where the inspector and tweens find its properties, and a kind that a plugin or a script adds while the app runs takes its properties from a type that the type registry already holds.
class ComponentRegistry final : private core::NamedEntries<RegisteredKind>::Holder {
  public:
    // A kind that a plugin or a script adds while the app runs: the registered type whose properties its nodes take, read and written through its accessors on the object that `Component::getTarget` of each node returns, the function that makes a node, the parts and states that its styles name, the events that its nodes report with `Component::emit` and the properties that the person changes by using a node, the values of the style that it declares for itself, the style of the kind with the styles of its variants, which the component styles of the theme apply over, whether it replaces the built-in kind of its name while it lives, and what its nodes share, without which they keep the kind they were made with once a hot reload adds the kind again.
    struct Kind {
        const core::TypeDescriptor* type = nullptr;
        std::function<std::unique_ptr<Component>()> create;
        std::vector<std::string> parts;
        std::vector<std::string> states{};
        std::vector<std::string> events{};
        std::vector<std::string> playerProperties{};
        std::vector<StyleProperty> styleProperties;
        Theme::KindStyles styles;
        bool replaces = false;
        std::shared_ptr<RegisteredKind::Shared> shared{};
    };

    ComponentRegistry(core::TypeRegistry& typeRegistry, const assets::Manager& assets);

    ComponentRegistry(const ComponentRegistry&) = delete;
    ComponentRegistry& operator=(const ComponentRegistry&) = delete;

    // Registers the kind of the engine of the given name, such as `slider`, whose class `T` describes it with its static method `describe(KindBuilder<T>&)`.
    template <typename T> void add(std::string kind) {
        std::shared_ptr<KindDescriptor> descriptor = describeKind<T>(kind, true);
        addEntry(std::make_shared<RegisteredKind>(RegisteredKind{.name = std::move(kind), .descriptor = std::move(descriptor), .create = &createNode<T>, .builtIn = true}));
    }

    // Registers a kind of C++ as the kinds of the engine register, whose nodes the function makes, until its owner ends or the connection disconnects, such as the kind of a plugin whose nodes draw through the services of the plugin. A plugin of the engine gives the full name of its kind, which makes it a kind of the engine. Throws `std::invalid_argument` for a name that another kind of the engine, or another added one, holds.
    template <typename T> core::Connection add(std::string kind, std::function<std::unique_ptr<Component>()> create, core::Lifetime owner) {
        const std::optional<std::string_view> shortName = core::BuiltInName::read(kind);
        const bool builtIn = shortName.has_value();
        std::string name(shortName.value_or(kind));
        std::shared_ptr<KindDescriptor> descriptor = describeKind<T>(name, builtIn);
        return added.add(std::make_shared<RegisteredKind>(RegisteredKind{.name = std::move(name), .descriptor = std::move(descriptor), .create = std::move(create), .builtIn = builtIn}), owner);
    }

    // Adds a kind of the given name until its owner ends or the connection disconnects, after which trees no longer build it while the nodes it made keep their description. Every property of the type becomes a property of the kind that lays the node out again when it changes. A kind that replaces a built-in kind builds the nodes of its name until it leaves, when the built-in kind builds them again. A kind of the name of one whose owner retires, as `core::Lifetime::isRetiring` tells while a hot reload runs, waits for that one to leave and takes its place, with its nodes when `RegisteredKind::Shared::takeOver` keeps them. A kind that takes the name of a built-in kind without replacing it answers that name in every tree, theme and call that names it short, while the full name goes on to mean the built-in kind. Throws `std::invalid_argument` for a name that another added kind holds or that starts as the full names of the engine do, for a replacement of a name that no built-in kind holds or that another replacement holds, for a kind without its type or the function that makes its nodes, for a property of the type that a kind of the UI already takes, such as `width`, for an event that every node reports, such as `press`, for a property that the person changes which the type does not have, and for a style of the kind or of a variant that names a part the kind does not have.
    core::Connection add(std::string kind, Kind description, const core::Lifetime& lifetime);

    // Whether a plugin or a script may add a kind of the name now, which no added kind holds or which a hot reload may hand over.
    [[nodiscard]] bool canAdd(std::string_view kind) const;

    // The number of the last kind that a hot reload changed under its nodes, which each such kind keeps in `KindDescriptor::getReload`, so a GUI finds its nodes that build and paint again.
    [[nodiscard]] std::uint64_t getReload() const noexcept {
        return reload;
    }

    // The sentence of a kind whose name another kind holds.
    [[nodiscard]] static std::string describeTaken(std::string_view kind);

    // Takes out every kind that plugins and scripts added and every property editor, with the functions that they hold, once the UI ended every GUI.
    void removeAdded() noexcept;

    [[nodiscard]] std::unique_ptr<Component> create(std::string_view kind) const;
    [[nodiscard]] bool contains(std::string_view kind) const;

    // The names that trees write for the kinds, in their order, with the full name of a kind of the engine whose name an added kind answers.
    [[nodiscard]] std::vector<std::string> getKinds() const;

    // The description of a kind, or null for a kind nobody registered.
    [[nodiscard]] const KindDescriptor* findKind(std::string_view kind) const;

    // The kinds whose events a node of a kind reports, that kind first: a collection also reports the events of the cells that it makes from the templates of its property `types`, which the caller gives as the node holds it. Empty for a kind nobody registered.
    [[nodiscard]] std::vector<const KindDescriptor*> findReporting(std::string_view kind, const core::Json& templates = {}) const;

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

    // The views that file previews show the files of each asset type with, which plugins add to.
    [[nodiscard]] FilePreviews& getFilePreviews() noexcept {
        return filePreviews;
    }
    [[nodiscard]] const FilePreviews& getFilePreviews() const noexcept {
        return filePreviews;
    }

    // Tells every kind whose nodes read a token that the change of theme changes, or whose component style changed, so their nodes resolve their styles and record their paint again.
    void changeTheme(const Theme::Changes& changes);

  private:
    using Kinds = std::map<std::string, std::shared_ptr<RegisteredKind>, std::less<>>;

    // Reads and writes a property of a kind added while the app runs through the property of its type, which the description of the property holds as its context.
    static void readTyped(const KindDescriptor::Property& property, PropertyReader& reader, Component& component);
    static void writeTyped(const KindDescriptor::Property& property, const Component& component, core::Json& values);
    [[nodiscard]] static core::Variant readValue(const core::TypeDescriptor::Property& typed, const KindDescriptor::Property& property, PropertyReader& reader);

    void addEntry(const std::shared_ptr<RegisteredKind>& entry) override;
    void removeEntry(const RegisteredKind& entry) override;
    bool takeOver(RegisteredKind& held, RegisteredKind& fresh) override;

    void collectKinds(const core::Json& tree, std::vector<const KindDescriptor*>& reporting) const;

    // Returns the kind that builds the nodes of the name, or null.
    [[nodiscard]] const RegisteredKind* findEntry(std::string_view kind) const;

    // Tells the kind of the engine of the name, and the one that replaces it, whether an added kind answers the name.
    void tellCovered(std::string_view kind);

    // Describes a kind of C++ by its class and registers its type, for a name that no other kind of the engine, or no other added one, holds.
    template <typename T> [[nodiscard]] std::shared_ptr<KindDescriptor> describeKind(const std::string& kind, bool builtIn) {
        auto descriptor = std::make_shared<KindDescriptor>(requireFree(kind, builtIn ? builtIns : additions), common.get());
        if (builtIn) {
            descriptor->fullName = core::BuiltInName::write(kind);
        }

        descriptor->parts = common->parts;
        KindBuilder<T> builder(*descriptor, types);
        T::describe(builder);
        descriptor->checkStyleProperties();
        descriptor->type = &types.add(builder.take());
        return descriptor;
    }

    template <typename T> [[nodiscard]] static std::unique_ptr<Component> createNode() {
        return std::make_unique<T>();
    }

    [[nodiscard]] static const std::string& requireFree(const std::string& kind, const Kinds& held);
    [[nodiscard]] const std::string& requireReplaceable(const std::string& kind) const;

    core::TypeRegistry& types;
    std::shared_ptr<KindDescriptor> common;

    // The kinds of the engine, the ones that replace them while they live and the ones that plugins and scripts added under names of their own, each by its short name.
    Kinds builtIns;
    Kinds replacements;
    Kinds additions;

    // The kinds that plugins and scripts added and the ones that replace a kind, each until its owner ends.
    core::NamedEntries<RegisteredKind> added{*this};
    std::uint64_t reload = 0;
    PropertyEditors propertyEditors;
    FilePreviews filePreviews;
};

} // namespace haylen::ui
