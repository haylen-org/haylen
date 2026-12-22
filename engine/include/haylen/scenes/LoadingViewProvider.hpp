// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `2d45234a2a33e9ec152be979749856d08fcda6157e5ae067f07f94e48fdc456e`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/scenes/LoadingViewClient.hpp"

namespace haylen::scenes {

// The base of an implementation of `haylen.scenes.LoadingView`, whose object fills the table of the contract with the functions of the class.
class LoadingViewProvider {
  public:
    virtual ~LoadingViewProvider() = default;

    LoadingViewProvider(const LoadingViewProvider&) = delete;
    LoadingViewProvider& operator=(const LoadingViewProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LoadingViewClient getClient() noexcept {
        return LoadingViewClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LoadingViewProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LoadingViewProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void release() noexcept = 0;

  protected:
    LoadingViewProvider() = default;

  private:
    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, LoadingViewClient::kName, "release", {}}, [&]() noexcept { static_cast<LoadingViewProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenScenesLoadingViewTable& getTable() noexcept {
        static constexpr HaylenScenesLoadingViewTable table{.release = &LoadingViewProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::scenes
