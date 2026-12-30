// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `358a364a9146bc59fc7035942ec3e5b5c2fee506d0bee2d97ccd5fb850cea702`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/GuiAnchorClient.hpp"
#include "haylen/ui/GuisClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.Guis`, whose object fills the table of the contract with the functions of the class.
class GuisProvider {
  public:
    virtual ~GuisProvider() = default;

    GuisProvider(const GuisProvider&) = delete;
    GuisProvider& operator=(const GuisProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] GuisClient getClient() noexcept {
        return GuisClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static GuisProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<GuisProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] GuisClient getInner() const noexcept {
        return GuisClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle mount(const haylen::core::Variant& tree, const GuisClient::Mount& options) = 0;
    virtual void unmount(HaylenHandle gui) = 0;
    virtual void set(HaylenHandle gui, std::string_view node, const haylen::core::Variant& properties) = 0;
    [[nodiscard]] virtual const haylen::core::Variant& get(HaylenHandle gui, std::string_view node, std::string_view property) = 0;
    virtual void replaceChildren(HaylenHandle gui, std::string_view node, const haylen::core::Variant& children) = 0;
    virtual void command(HaylenHandle gui, std::string_view node, std::string_view name, const haylen::core::Variant& arguments) = 0;
    virtual void show(HaylenHandle gui) = 0;
    virtual void hide(HaylenHandle gui) = 0;
    [[nodiscard]] virtual bool isVisible(HaylenHandle gui) = 0;
    virtual void setAnchor(HaylenHandle gui, GuiAnchorClient anchor) = 0;
    virtual void clearAnchor(HaylenHandle gui) = 0;
    virtual HaylenHandle listen(HaylenHandle gui, std::string_view node, std::string_view event, HaylenCallback listener, HaylenOwner owner) = 0;
    virtual void removeListener(HaylenHandle listener) = 0;
    [[nodiscard]] virtual haylen::math::Rect2D getBounds(HaylenHandle gui, std::string_view node) = 0;
    [[nodiscard]] virtual std::uint32_t getCount() noexcept = 0;
    [[nodiscard]] virtual HaylenHandle listenAll(HaylenCallback listener, HaylenOwner owner) {
        if (inner.table != nullptr) {
            return getInner().listenAll(listener, owner);
        }
        haylen::core::ContractArguments::release(listener);
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The service hears the events of one GUI at a time.");
    }

  protected:
    GuisProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult mountEntry(void* self, HaylenVariant tree, const HaylenUiGuisMount* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuisClient::kName, "mount", {{options == nullptr ? nullptr : &options->header, HAYLEN_UI_GUIS_MOUNT_TYPE, "haylen.ui.Guis.Mount"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<GuisProvider*>(self)->getKnownChains(), GuisClient::kName, "mount");
            *result = static_cast<GuisProvider*>(self)->mount(haylen::core::ContractValues::fromC(tree), GuisClient::Mount::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult unmountEntry(void* self, HaylenHandle gui, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuisClient::kName, "unmount", {}}, [&] { static_cast<GuisProvider*>(self)->unmount(gui); });
    }

    static HaylenResult setEntry(void* self, HaylenHandle gui, HaylenString node, HaylenVariant properties, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuisClient::kName, "set", {}}, [&] { static_cast<GuisProvider*>(self)->set(gui, haylen::core::ContractValues::fromC(node), haylen::core::ContractValues::fromC(properties)); });
    }

    static HaylenResult getEntry(void* self, HaylenHandle gui, HaylenString node, HaylenString property, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuisClient::kName, "get", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<GuisProvider*>(self)->get(gui, haylen::core::ContractValues::fromC(node), haylen::core::ContractValues::fromC(property))); });
    }

    static HaylenResult replaceChildrenEntry(void* self, HaylenHandle gui, HaylenString node, HaylenVariant children, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuisClient::kName, "replaceChildren", {}}, [&] { static_cast<GuisProvider*>(self)->replaceChildren(gui, haylen::core::ContractValues::fromC(node), haylen::core::ContractValues::fromC(children)); });
    }

    static HaylenResult commandEntry(void* self, HaylenHandle gui, HaylenString node, HaylenString name, HaylenVariant arguments, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuisClient::kName, "command", {}}, [&] { static_cast<GuisProvider*>(self)->command(gui, haylen::core::ContractValues::fromC(node), haylen::core::ContractValues::fromC(name), haylen::core::ContractValues::fromC(arguments)); });
    }

    static HaylenResult showEntry(void* self, HaylenHandle gui, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuisClient::kName, "show", {}}, [&] { static_cast<GuisProvider*>(self)->show(gui); });
    }

    static HaylenResult hideEntry(void* self, HaylenHandle gui, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuisClient::kName, "hide", {}}, [&] { static_cast<GuisProvider*>(self)->hide(gui); });
    }

    static HaylenResult isVisibleEntry(void* self, HaylenHandle gui, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuisClient::kName, "isVisible", {}}, [&] { *result = static_cast<GuisProvider*>(self)->isVisible(gui); });
    }

    static HaylenResult setAnchorEntry(void* self, HaylenHandle gui, HaylenObject anchor, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuisClient::kName, "setAnchor", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release<GuiAnchorClient>(anchor);
        }, [&](auto& handed) {
            haylen::core::ContractArguments::requireWhole<GuiAnchorClient>(anchor, GuisClient::kName, "setAnchor", "anchor");
            handed.pass();
            static_cast<GuisProvider*>(self)->setAnchor(gui, GuiAnchorClient(anchor));
        });
        // clang-format on
    }

    static HaylenResult clearAnchorEntry(void* self, HaylenHandle gui, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuisClient::kName, "clearAnchor", {}}, [&] { static_cast<GuisProvider*>(self)->clearAnchor(gui); });
    }

    static HaylenResult listenEntry(void* self, HaylenHandle gui, HaylenString node, HaylenString event, HaylenCallback listener, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuisClient::kName, "listen", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(listener);
        }, [&](auto& handed) {
            handed.pass();
            *result = static_cast<GuisProvider*>(self)->listen(gui, haylen::core::ContractValues::fromC(node), haylen::core::ContractValues::fromC(event), listener, owner);
        });
        // clang-format on
    }

    static HaylenResult removeListenerEntry(void* self, HaylenHandle listener, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuisClient::kName, "removeListener", {}}, [&] { static_cast<GuisProvider*>(self)->removeListener(listener); });
    }

    static HaylenResult getBoundsEntry(void* self, HaylenHandle gui, HaylenString node, HaylenRect* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuisClient::kName, "getBounds", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<GuisProvider*>(self)->getBounds(gui, haylen::core::ContractValues::fromC(node))); });
    }

    static uint32_t getCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GuisClient::kName, "getCount", {}}, [&]() noexcept { return static_cast<GuisProvider*>(self)->getCount(); });
    }

    static HaylenResult listenAllEntry(void* self, HaylenCallback listener, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuisClient::kName, "listenAll", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(listener);
        }, [&](auto& handed) {
            handed.pass();
            *result = static_cast<GuisProvider*>(self)->listenAll(listener, owner);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenUiGuisTable& getTable() noexcept {
        static constexpr HaylenUiGuisTable table{.mount = &GuisProvider::mountEntry, .unmount = &GuisProvider::unmountEntry, .set = &GuisProvider::setEntry, .get = &GuisProvider::getEntry, .replaceChildren = &GuisProvider::replaceChildrenEntry, .command = &GuisProvider::commandEntry, .show = &GuisProvider::showEntry, .hide = &GuisProvider::hideEntry, .isVisible = &GuisProvider::isVisibleEntry, .setAnchor = &GuisProvider::setAnchorEntry, .clearAnchor = &GuisProvider::clearAnchorEntry, .listen = &GuisProvider::listenEntry, .removeListener = &GuisProvider::removeListenerEntry, .getBounds = &GuisProvider::getBoundsEntry, .getCount = &GuisProvider::getCountEntry, .listenAll = &GuisProvider::listenAllEntry};
        return table;
    }
};

} // namespace haylen::ui
