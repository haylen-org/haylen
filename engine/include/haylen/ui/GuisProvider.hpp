// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `5c1ffd4cf64407d674a601806813443a9f297dcf98a44c08aedeb1d2a896a314`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Rect2D.hpp"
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle mount(const core::Variant& tree, const GuisClient::Mount& options) = 0;
    virtual void unmount(HaylenHandle gui) = 0;
    virtual void set(HaylenHandle gui, std::string_view node, const core::Variant& properties) = 0;
    [[nodiscard]] virtual math::Rect2D getBounds(HaylenHandle gui, std::string_view node) = 0;
    [[nodiscard]] virtual std::uint32_t getCount() noexcept = 0;

  protected:
    GuisProvider() = default;

  private:
    static HaylenResult mountEntry(void* self, HaylenVariant tree, const HaylenUiGuisMount* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, GuisClient::kName, "mount", {{options == nullptr ? nullptr : &options->header, HAYLEN_UI_GUIS_MOUNT_TYPE, "haylen.ui.Guis.Mount"}}}, [&] {
            core::ContractChain::requireKnown(options->header.next, static_cast<GuisProvider*>(self)->getKnownChains(), GuisClient::kName, "mount");
            *result = static_cast<GuisProvider*>(self)->mount(core::ContractValues::fromC(tree), GuisClient::Mount::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult unmountEntry(void* self, HaylenHandle gui, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, GuisClient::kName, "unmount", {}}, [&] { static_cast<GuisProvider*>(self)->unmount(gui); });
    }

    static HaylenResult setEntry(void* self, HaylenHandle gui, HaylenString node, HaylenVariant properties, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, GuisClient::kName, "set", {}}, [&] { static_cast<GuisProvider*>(self)->set(gui, core::ContractValues::fromC(node), core::ContractValues::fromC(properties)); });
    }

    static HaylenResult getBoundsEntry(void* self, HaylenHandle gui, HaylenString node, HaylenRect* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, GuisClient::kName, "getBounds", {}}, [&] { *result = core::ContractValues::toC(static_cast<GuisProvider*>(self)->getBounds(gui, core::ContractValues::fromC(node))); });
    }

    static uint32_t getCountEntry(void* self) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, GuisClient::kName, "getCount", {}}, [&]() noexcept { return static_cast<GuisProvider*>(self)->getCount(); });
    }

    [[nodiscard]] static const HaylenUiGuisTable& getTable() noexcept {
        static constexpr HaylenUiGuisTable table{.mount = &GuisProvider::mountEntry, .unmount = &GuisProvider::unmountEntry, .set = &GuisProvider::setEntry, .getBounds = &GuisProvider::getBoundsEntry, .getCount = &GuisProvider::getCountEntry};
        return table;
    }
};

} // namespace haylen::ui
