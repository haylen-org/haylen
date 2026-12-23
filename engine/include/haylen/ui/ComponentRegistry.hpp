#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/KindDescriptor.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/style/StyleProperty.hpp"
#include "haylen/ui/tools/FilePreviews.hpp"
#include "haylen/ui/tools/PropertyEditors.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::ui {

// Holds the kinds of nodes that trees name, each with the description of its properties, parts, states and events, and creates their nodes, so a kind nobody registered is refused by name rather than drawn as nothing. Registering a kind of C++ registers its C++ type and its events in the type registry of the engine, where the inspector and tweens find its properties, and a kind that a plugin or a script adds while the app runs takes its properties from a type that the type registry already holds.
class ComponentRegistry final {
  public:
    // A kind that a plugin or a script adds while the app runs: the registered type whose properties its nodes take, read and written through its accessors on the object that `Component::getTarget` of each node returns, the function that makes a node, the parts and states that its styles name, the values of the style that it declares for itself, the style of the kind with the styles of its variants, which the component styles of the theme apply over, and whether it replaces the built-in kind of its name while it lives.
    struct Kind {
        const core::TypeDescriptor* type = nullptr;
        std::function<std::unique_ptr<Component>()> create;
        std::vector<std::string> parts;
        std::vector<std::string> states{};
        std::vector<StyleProperty> styleProperties;
        Theme::KindStyles styles;
        bool replaces = false;
    };

    ComponentRegistry(core::TypeRegistry& typeRegistry, const assets::Manager& assets);

    ComponentRegistry(const ComponentRegistry&) = delete;
    ComponentRegistry& operator=(const ComponentRegistry&) = delete;

    // Registers the kind of the given name, such as `slider`, whose class `T` describes it with its static method `describe(KindBuilder<T>&)`.
    template <typename T> void add(std::string kind) {
        std::shared_ptr<KindDescriptor> descriptor = describeKind<T>(kind);
        Entry entry{.descriptor = std::move(descriptor), .create = &createNode<T>};
        kinds.emplace(std::move(kind), std::move(entry));
    }

    // Registers a kind of C++ as the kinds of the engine register, whose nodes the function makes, until its owner ends or the connection disconnects, such as the kind of a plugin whose nodes draw through the services of the plugin. Throws `std::invalid_argument` for a name that a kind holds.
    template <typename T> [[nodiscard]] core::Connection add(std::string kind, std::function<std::unique_ptr<Component>()> create, core::Lifetime owner) {
        std::shared_ptr<KindDescriptor> descriptor = describeKind<T>(kind);
        auto added = std::make_shared<Added>();
        added->owner = std::move(owner);
        Entry entry{.descriptor = std::move(descriptor), .create = std::move(create), .added = added};
        kinds.emplace(std::move(kind), std::move(entry));
        return core::Connection(added);
    }

    // Adds a kind of the given name until its owner ends or the connection disconnects, after which trees no longer build it while the nodes it made keep their description. Every property of the type becomes a property of the kind that lays the node out again when it changes. A kind that replaces a built-in kind builds the nodes of its name until it leaves, when the built-in kind builds them again. Throws `std::invalid_argument` for a name that a kind holds, the name of a built-in kind that the kind does not replace among them, for a replacement of a name that no built-in kind holds or that another replacement holds, for a kind without its type or the function that makes its nodes, for a property of the type that a kind of the UI already takes, such as `width`, and for a style of the kind or of a variant that names a part the kind does not have.
    [[nodiscard]] core::Connection add(std::string kind, Kind description, core::Lifetime lifetime);

    // Takes out every kind that plugins and scripts added and every property editor, with the functions that they hold, once the UI has no GUI left, while the nodes that a GUI of an app still holds keep their descriptions.
    void removeAdded() noexcept;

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

    // The views that file previews show the files of each asset type with, which plugins add to.
    [[nodiscard]] FilePreviews& getFilePreviews() noexcept {
        return filePreviews;
    }
    [[nodiscard]] const FilePreviews& getFilePreviews() const noexcept {
        return filePreviews;
    }

    // Gives the revision to every kind whose nodes read a token that the change of theme changes, or whose component style changed, so their nodes resolve their styles and record their paint again.
    void changeTheme(const Theme::Changes& changes, std::uint64_t revision);

  private:
    // The connection of a kind added while the app runs, which ends the kind once disconnected or once its owner ended.
    struct Added final : core::Connection::Link {
        core::Lifetime owner;
        bool connected = true;

        void disconnect() override {
            connected = false;
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected && !owner.isEnded();
        }
        void setBlocked(bool value) override;
        [[nodiscard]] bool isBlocked() const noexcept override {
            return false;
        }
    };

    struct Entry {
        std::shared_ptr<KindDescriptor> descriptor;
        std::function<std::unique_ptr<Component>()> create;
        std::shared_ptr<Added> added{};

        [[nodiscard]] bool isLive() const noexcept {
            return added == nullptr || added->isConnected();
        }
    };

    // Reads and writes a property of a kind added while the app runs through the property of its type, which the description of the property holds as its context.
    static void readTyped(const KindDescriptor::Property& property, PropertyReader& reader, Component& component);
    static void writeTyped(const KindDescriptor::Property& property, const Component& component, core::Json& values);
    [[nodiscard]] static core::Variant readValue(const core::TypeDescriptor::Property& typed, const KindDescriptor::Property& property, PropertyReader& reader);

    // Returns the entry of a kind whose connection still holds, or null.
    [[nodiscard]] const Entry* findLive(std::string_view kind) const;

    // Describes a kind of C++ by its class and registers its type, for a name that no kind holds.
    template <typename T> [[nodiscard]] std::shared_ptr<KindDescriptor> describeKind(const std::string& kind) {
        auto descriptor = std::make_shared<KindDescriptor>(checkName(kind), common.get());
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

    [[nodiscard]] const std::string& checkName(const std::string& kind);
    [[nodiscard]] const std::string& checkReplaced(const std::string& kind);

    core::TypeRegistry& types;
    std::shared_ptr<KindDescriptor> common;
    std::map<std::string, Entry, std::less<>> kinds;
    // The kinds that replace built-in kinds of their names while they live.
    std::map<std::string, Entry, std::less<>> replacements;
    PropertyEditors propertyEditors;
    FilePreviews filePreviews;
};

} // namespace haylen::ui
