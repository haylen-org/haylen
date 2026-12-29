// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `d99a3ef1ed66ae5d9eee1c7c55f445b14ed8237095dee63296152010f782ce6f`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/nodes/Origins3DClient.hpp"

namespace haylen::nodes {

// The base of an implementation of `haylen.nodes.Origins3D`, whose object fills the table of the contract with the functions of the class.
class Origins3DProvider {
  public:
    virtual ~Origins3DProvider() = default;

    Origins3DProvider(const Origins3DProvider&) = delete;
    Origins3DProvider& operator=(const Origins3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Origins3DClient getClient() noexcept {
        return Origins3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Origins3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Origins3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Origins3DClient getInner() const noexcept {
        return Origins3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual haylen::math::DVec3 getOrigin(std::uint64_t tree) = 0;
    virtual void shift(std::uint64_t tree, haylen::math::DVec3 offset) = 0;
    virtual void follow(std::uint64_t tree, std::uint64_t node, float distance, float step) = 0;
    virtual void unfollow(std::uint64_t tree) = 0;

  protected:
    Origins3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult getOriginEntry(void* self, uint64_t tree, HaylenDVec3* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Origins3DClient::kName, "getOrigin", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Origins3DProvider*>(self)->getOrigin(tree)); });
    }

    static HaylenResult shiftEntry(void* self, uint64_t tree, HaylenDVec3 offset, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Origins3DClient::kName, "shift", {}}, [&] { static_cast<Origins3DProvider*>(self)->shift(tree, haylen::core::ContractValues::fromC(offset)); });
    }

    static HaylenResult followEntry(void* self, uint64_t tree, uint64_t node, float distance, float step, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Origins3DClient::kName, "follow", {}}, [&] { static_cast<Origins3DProvider*>(self)->follow(tree, node, distance, step); });
    }

    static HaylenResult unfollowEntry(void* self, uint64_t tree, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Origins3DClient::kName, "unfollow", {}}, [&] { static_cast<Origins3DProvider*>(self)->unfollow(tree); });
    }

    [[nodiscard]] static const HaylenNodesOrigins3DTable& getTable() noexcept {
        static constexpr HaylenNodesOrigins3DTable table{.getOrigin = &Origins3DProvider::getOriginEntry, .shift = &Origins3DProvider::shiftEntry, .follow = &Origins3DProvider::followEntry, .unfollow = &Origins3DProvider::unfollowEntry};
        return table;
    }
};

} // namespace haylen::nodes
