// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `ef955f1f8832836a660127f7394ea90c02703e7c1e8564cb1324876c5e2a57e7`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/GlContextClient.hpp"
#include "haylen/gpu/NativeHandles.hpp"

namespace haylen::gpu {

// The base of an implementation of `haylen.gpu.GlContext`, whose object fills the table of the contract with the functions of the class.
class GlContextProvider {
  public:
    virtual ~GlContextProvider() = default;

    GlContextProvider(const GlContextProvider&) = delete;
    GlContextProvider& operator=(const GlContextProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] GlContextClient getClient() noexcept {
        return GlContextClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static GlContextProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<GlContextProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void makeCurrent() = 0;
    virtual void swapBuffers() = 0;
    virtual void setSwapInterval(std::int32_t value) = 0;
    [[nodiscard]] virtual std::uint64_t getProcAddress(std::string_view name) = 0;
    [[nodiscard]] virtual std::int32_t getLossCount() noexcept = 0;
    [[nodiscard]] virtual std::string_view showDisplayP3() = 0;
    [[nodiscard]] virtual NativeHandles getNativeHandles() = 0;

  protected:
    GlContextProvider() = default;

  private:
    static HaylenResult makeCurrentEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GlContextClient::kName, "makeCurrent", {}}, [&] { static_cast<GlContextProvider*>(self)->makeCurrent(); });
    }

    static HaylenResult swapBuffersEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GlContextClient::kName, "swapBuffers", {}}, [&] { static_cast<GlContextProvider*>(self)->swapBuffers(); });
    }

    static HaylenResult setSwapIntervalEntry(void* self, int32_t value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GlContextClient::kName, "setSwapInterval", {}}, [&] { static_cast<GlContextProvider*>(self)->setSwapInterval(value); });
    }

    static HaylenResult getProcAddressEntry(void* self, HaylenString name, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GlContextClient::kName, "getProcAddress", {}}, [&] { *result = static_cast<GlContextProvider*>(self)->getProcAddress(haylen::core::ContractValues::fromC(name)); });
    }

    static int32_t getLossCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GlContextClient::kName, "getLossCount", {}}, [&]() noexcept { return static_cast<GlContextProvider*>(self)->getLossCount(); });
    }

    static HaylenResult showDisplayP3Entry(void* self, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GlContextClient::kName, "showDisplayP3", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<GlContextProvider*>(self)->showDisplayP3()); });
    }

    static HaylenResult getNativeHandlesEntry(void* self, HaylenGpuNativeHandles* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GlContextClient::kName, "getNativeHandles", {}}, [&] { *result = NativeHandles::toC(static_cast<GlContextProvider*>(self)->getNativeHandles()); });
    }

    [[nodiscard]] static const HaylenGpuGlContextTable& getTable() noexcept {
        static constexpr HaylenGpuGlContextTable table{.makeCurrent = &GlContextProvider::makeCurrentEntry, .swapBuffers = &GlContextProvider::swapBuffersEntry, .setSwapInterval = &GlContextProvider::setSwapIntervalEntry, .getProcAddress = &GlContextProvider::getProcAddressEntry, .getLossCount = &GlContextProvider::getLossCountEntry, .showDisplayP3 = &GlContextProvider::showDisplayP3Entry, .getNativeHandles = &GlContextProvider::getNativeHandlesEntry};
        return table;
    }
};

} // namespace haylen::gpu
