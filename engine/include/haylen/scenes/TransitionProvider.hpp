// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `8adc9db2f72e8b43285a592c7913aaf1c75005d906b8b9d49326d59215eb59e1`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/scenes/TransitionClient.hpp"

namespace haylen::scenes {

// The base of an implementation of `haylen.scenes.Transition`, whose object fills the table of the contract with the functions of the class.
class TransitionProvider {
  public:
    virtual ~TransitionProvider() = default;

    TransitionProvider(const TransitionProvider&) = delete;
    TransitionProvider& operator=(const TransitionProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TransitionClient getClient() noexcept {
        return TransitionClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TransitionProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TransitionProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void release() noexcept = 0;

  protected:
    TransitionProvider() = default;

  private:
    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TransitionClient::kName, "release", {}}, [&]() noexcept { static_cast<TransitionProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenScenesTransitionTable& getTable() noexcept {
        static constexpr HaylenScenesTransitionTable table{.release = &TransitionProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::scenes
