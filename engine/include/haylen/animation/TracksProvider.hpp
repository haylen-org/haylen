// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `b3ee1e5382e4194acf2d7177589775afae5bba4c23b6a86313ae3b80a293e614`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/animation/TrackClient.hpp"
#include "haylen/animation/TracksClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation {

// The base of an implementation of `haylen.animation.Tracks`, whose object fills the table of the contract with the functions of the class.
class TracksProvider {
  public:
    virtual ~TracksProvider() = default;

    TracksProvider(const TracksProvider&) = delete;
    TracksProvider& operator=(const TracksProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TracksClient getClient() noexcept {
        return TracksClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TracksProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TracksProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] TracksClient getInner() const noexcept {
        return TracksClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, TrackClient track, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle track) = 0;
    [[nodiscard]] virtual TrackClient find(std::string_view name) = 0;

  protected:
    TracksProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject track, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TracksClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<TrackClient>(track, TracksClient::kName, "add", "track");
            haylen::core::ContractArguments::requireOwner(owner, TracksClient::kName, "add", "owner");
            *result = static_cast<TracksProvider*>(self)->add(haylen::core::ContractValues::fromC(name), TrackClient(track), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle track, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TracksClient::kName, "remove", {}}, [&] { static_cast<TracksProvider*>(self)->remove(track); });
    }

    static HaylenResult findEntry(void* self, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TracksClient::kName, "find", {}}, [&] { *result = static_cast<TracksProvider*>(self)->find(haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    [[nodiscard]] static const HaylenAnimationTracksTable& getTable() noexcept {
        static constexpr HaylenAnimationTracksTable table{.add = &TracksProvider::addEntry, .remove = &TracksProvider::removeEntry, .find = &TracksProvider::findEntry};
        return table;
    }
};

} // namespace haylen::animation
