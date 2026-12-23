#pragma once

#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/debug/Inspector.hpp"

namespace haylen::debug {

// Lists and edits, under the root `objects` of the inspector, the objects of registered types that native code watches by name, through the properties that their types mark with `inspect`. The roots that plugins add list their own values, and every other root belongs to the provider of the scripts of the app, which this hands the paths of those roots to.
class TypeInspector final : public Inspector::Provider {
  public:
    static constexpr std::string_view kRoot = "objects";

    // Gives the provider of the values of the scripts of the app, such as the values of its Lua state, or none.
    void setScripts(Inspector::Provider* value) noexcept {
        scripts = value;
    }

    // Lists the object under the name until its owner ends or `unwatch` takes it away, so the inspector never reads an object that is gone. Throws `std::invalid_argument` for an empty name, a name that another object holds or an owner that already ended.
    void watch(std::string name, const core::TypeDescriptor& type, void* object, core::Lifetime owner);
    void unwatch(std::string_view name) noexcept;

    // Adds a root under the name, which lists after the roots of the scripts and before `objects` and takes the place of a root of the scripts with the same name, until the connection disconnects or the owner ends, while blocking the connection hides it. Throws `std::invalid_argument` for an empty name, `objects`, a name that another added root holds or an owner that already ended.
    core::Connection addRoot(std::string name, std::shared_ptr<Inspector::Root> root, core::Lifetime owner = {});

    void list(std::span<const std::string> path, Inspector::Listing& listing) override;
    void set(std::span<const std::string> path, std::string_view text) override;
    bool select(const Picking::Tag& tag) override;
    void clearSelection() override;

  private:
    struct Watched {
        std::string name;
        const core::TypeDescriptor* type = nullptr;
        void* object = nullptr;
        core::Lifetime owner;
    };

    // An added root and the link of its connection, which ends once the root is removed.
    struct RootEntry final : core::Connection::Link {
        TypeInspector* inspector = nullptr;
        std::string name;
        std::shared_ptr<Inspector::Root> root;
        core::Lifetime owner;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return inspector != nullptr && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    void dropEnded() noexcept;
    [[nodiscard]] Inspector::Root* findRoot(std::string_view name) const;
    void listAddedRoots(Inspector::Listing& listing) const;
    [[nodiscard]] Watched& at(std::string_view name);
    [[nodiscard]] Inspector::Provider& requireScripts(std::span<const std::string> path) const;
    void listRoots(std::span<const std::string> path, Inspector::Listing& listing);
    void listObjects(Inspector::Listing& listing) const;
    void listProperties(const Watched& watched, Inspector::Listing& listing);
    [[nodiscard]] static const core::TypeDescriptor::Property& findInspected(const Watched& watched, std::string_view name);
    static void describe(const core::TypeDescriptor::Property& property, const core::Variant& value, Inspector::Entry& entry);
    static void describeMetadata(const core::TypeDescriptor::Property& property, Inspector::Metadata& metadata);
    static void describeValue(const core::TypeDescriptor::Property& property, const core::Variant& value, std::string& text);
    template <typename Number> static void appendNumber(std::string& text, Number value);
    static void appendTuple(std::string& text, std::initializer_list<float> values);
    [[nodiscard]] static core::Variant readText(const core::TypeDescriptor::Property& property, std::string_view text);
    [[nodiscard]] static bool isEditable(const core::TypeDescriptor::Property& property) noexcept;

    // The watched objects, sorted by name.
    std::vector<Watched> objects;

    // The properties of the listing in progress, which keeps its storage between listings.
    std::vector<const core::TypeDescriptor::Property*> listed;
    std::vector<std::shared_ptr<RootEntry>> roots;
    Inspector::Provider* scripts = nullptr;
};

} // namespace haylen::debug
