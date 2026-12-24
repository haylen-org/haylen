// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `1a92f61cb81dcdd597b92d4e69bb8bb9ffe7413b92fa18e60379d8166f8a2c4d`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/WindowTransactionsListenerClient.hpp"

namespace haylen::gpu {

// The base of an implementation of `haylen.gpu.WindowTransactionsListener`, whose object fills the table of the contract with the functions of the class.
class WindowTransactionsListenerProvider {
  public:
    virtual ~WindowTransactionsListenerProvider() = default;

    WindowTransactionsListenerProvider(const WindowTransactionsListenerProvider&) = delete;
    WindowTransactionsListenerProvider& operator=(const WindowTransactionsListenerProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WindowTransactionsListenerClient getClient() noexcept {
        return WindowTransactionsListenerClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static WindowTransactionsListenerProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<WindowTransactionsListenerProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void released(std::uint32_t id, std::int32_t fence) noexcept = 0;
    virtual void committed() noexcept = 0;

  protected:
    WindowTransactionsListenerProvider() = default;

  private:
    static void releasedEntry(void* self, uint32_t id, int32_t fence) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<WindowTransactionsListenerProvider*>(self)->released(id, fence); });
    }

    static void committedEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<WindowTransactionsListenerProvider*>(self)->committed(); });
    }

    [[nodiscard]] static const HaylenGpuWindowTransactionsListenerTable& getTable() noexcept {
        static constexpr HaylenGpuWindowTransactionsListenerTable table{.released = &WindowTransactionsListenerProvider::releasedEntry, .committed = &WindowTransactionsListenerProvider::committedEntry};
        return table;
    }
};

} // namespace haylen::gpu
