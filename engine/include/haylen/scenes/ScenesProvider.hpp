// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `313f39a1f34fb1092e4e6004a99b36858a01e895117ea828263c1aebea5f3f16`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/scenes/ScenesClient.hpp"

namespace haylen::scenes {

// The base of an implementation of `haylen.scenes.Scenes`, whose object fills the table of the contract with the functions of the class.
class ScenesProvider {
  public:
    virtual ~ScenesProvider() = default;

    ScenesProvider(const ScenesProvider&) = delete;
    ScenesProvider& operator=(const ScenesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ScenesClient getClient() noexcept {
        return ScenesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ScenesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ScenesProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle push(std::string_view type, const ScenesClient::Change& options) = 0;
    [[nodiscard]] virtual HaylenHandle replace(std::string_view type, const ScenesClient::Change& options) = 0;
    virtual void pop(const ScenesClient::Change& options) = 0;
    [[nodiscard]] virtual HaylenOwner getOwner(HaylenHandle scene) = 0;
    [[nodiscard]] virtual std::uint32_t getDepth() noexcept = 0;
    [[nodiscard]] virtual bool isTransitioning() noexcept = 0;

  protected:
    ScenesProvider() = default;

  private:
    static HaylenResult pushEntry(void* self, HaylenString type, const HaylenScenesScenesChange* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "push", {{options == nullptr ? nullptr : &options->header, HAYLEN_SCENES_SCENES_CHANGE_TYPE, "haylen.scenes.Scenes.Change"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ScenesProvider*>(self)->getKnownChains(), ScenesClient::kName, "push");
            *result = static_cast<ScenesProvider*>(self)->push(haylen::core::ContractValues::fromC(type), ScenesClient::Change::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult replaceEntry(void* self, HaylenString type, const HaylenScenesScenesChange* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "replace", {{options == nullptr ? nullptr : &options->header, HAYLEN_SCENES_SCENES_CHANGE_TYPE, "haylen.scenes.Scenes.Change"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ScenesProvider*>(self)->getKnownChains(), ScenesClient::kName, "replace");
            *result = static_cast<ScenesProvider*>(self)->replace(haylen::core::ContractValues::fromC(type), ScenesClient::Change::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult popEntry(void* self, const HaylenScenesScenesChange* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "pop", {{options == nullptr ? nullptr : &options->header, HAYLEN_SCENES_SCENES_CHANGE_TYPE, "haylen.scenes.Scenes.Change"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ScenesProvider*>(self)->getKnownChains(), ScenesClient::kName, "pop");
            static_cast<ScenesProvider*>(self)->pop(ScenesClient::Change::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult getOwnerEntry(void* self, HaylenHandle scene, HaylenOwner* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "getOwner", {}}, [&] { *result = static_cast<ScenesProvider*>(self)->getOwner(scene); });
    }

    static uint32_t getDepthEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "getDepth", {}}, [&]() noexcept { return static_cast<ScenesProvider*>(self)->getDepth(); });
    }

    static bool isTransitioningEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ScenesClient::kName, "isTransitioning", {}}, [&]() noexcept { return static_cast<ScenesProvider*>(self)->isTransitioning(); });
    }

    [[nodiscard]] static const HaylenScenesScenesTable& getTable() noexcept {
        static constexpr HaylenScenesScenesTable table{.push = &ScenesProvider::pushEntry, .replace = &ScenesProvider::replaceEntry, .pop = &ScenesProvider::popEntry, .getOwner = &ScenesProvider::getOwnerEntry, .getDepth = &ScenesProvider::getDepthEntry, .isTransitioning = &ScenesProvider::isTransitioningEntry};
        return table;
    }
};

} // namespace haylen::scenes
