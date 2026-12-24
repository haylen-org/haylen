// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `57a2129c03a3a5a7bd69f493d319c9f1859bca598c5657ea6ede1a4b73ddff76`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/WindowTransactionsClient.hpp"
#include "haylen/gpu/WindowTransactionsListenerClient.hpp"

namespace haylen::gpu {

// The base of an implementation of `haylen.gpu.WindowTransactions`, whose object fills the table of the contract with the functions of the class.
class WindowTransactionsProvider {
  public:
    virtual ~WindowTransactionsProvider() = default;

    WindowTransactionsProvider(const WindowTransactionsProvider&) = delete;
    WindowTransactionsProvider& operator=(const WindowTransactionsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] WindowTransactionsClient getClient() noexcept {
        return WindowTransactionsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static WindowTransactionsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<WindowTransactionsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool isAvailable() = 0;
    virtual void listen(WindowTransactionsListenerClient listener) noexcept = 0;
    [[nodiscard]] virtual bool isCommitted() noexcept = 0;
    virtual void present(const WindowTransactionsClient::Frame& frame) = 0;
    [[nodiscard]] virtual bool preparePlainPresent() = 0;

  protected:
    WindowTransactionsProvider() = default;

  private:
    static HaylenResult isAvailableEntry(void* self, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowTransactionsClient::kName, "isAvailable", {}}, [&] { *result = static_cast<WindowTransactionsProvider*>(self)->isAvailable(); });
    }

    static void listenEntry(void* self, HaylenObject listener) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowTransactionsClient::kName, "listen", {}}, [&]() noexcept { static_cast<WindowTransactionsProvider*>(self)->listen(WindowTransactionsListenerClient(listener)); });
    }

    static bool isCommittedEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, WindowTransactionsClient::kName, "isCommitted", {}}, [&]() noexcept { return static_cast<WindowTransactionsProvider*>(self)->isCommitted(); });
    }

    static HaylenResult presentEntry(void* self, const HaylenGpuWindowTransactionsFrame* frame, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowTransactionsClient::kName, "present", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_GPU_WINDOW_TRANSACTIONS_FRAME_TYPE, "haylen.gpu.WindowTransactions.Frame"}}}, [&] {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<WindowTransactionsProvider*>(self)->getKnownChains(), WindowTransactionsClient::kName, "present");
            static_cast<WindowTransactionsProvider*>(self)->present(WindowTransactionsClient::Frame::fromC(*frame));
        });
        // clang-format on
    }

    static HaylenResult preparePlainPresentEntry(void* self, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, WindowTransactionsClient::kName, "preparePlainPresent", {}}, [&] { *result = static_cast<WindowTransactionsProvider*>(self)->preparePlainPresent(); });
    }

    [[nodiscard]] static const HaylenGpuWindowTransactionsTable& getTable() noexcept {
        static constexpr HaylenGpuWindowTransactionsTable table{.isAvailable = &WindowTransactionsProvider::isAvailableEntry, .listen = &WindowTransactionsProvider::listenEntry, .isCommitted = &WindowTransactionsProvider::isCommittedEntry, .present = &WindowTransactionsProvider::presentEntry, .preparePlainPresent = &WindowTransactionsProvider::preparePlainPresentEntry};
        return table;
    }
};

} // namespace haylen::gpu
