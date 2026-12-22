// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `f7d9541b0a2f2ae1be3d08a65a37f74ce14297c25166f931f7b27ba9e3ac5903`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/scenes/SceneClient.hpp"

namespace haylen::scenes {

// The base of an implementation of `haylen.scenes.Scene`, whose object fills the table of the contract with the functions of the class.
class SceneProvider {
  public:
    virtual ~SceneProvider() = default;

    SceneProvider(const SceneProvider&) = delete;
    SceneProvider& operator=(const SceneProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SceneClient getClient() noexcept {
        return SceneClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SceneProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SceneProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void release() noexcept = 0;

  protected:
    SceneProvider() = default;

  private:
    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SceneClient::kName, "release", {}}, [&]() noexcept { static_cast<SceneProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenScenesSceneTable& getTable() noexcept {
        static constexpr HaylenScenesSceneTable table{.release = &SceneProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::scenes
