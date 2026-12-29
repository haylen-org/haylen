// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `2839a77f4051b0dbf54bda3099ca4e876a39020b811ff804b62dc75a6e523dce`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/NativeHandles.hpp"
#include "haylen/gpu/NativeInteropClient.hpp"

namespace haylen::gpu {

// The base of an implementation of `haylen.gpu.NativeInterop`, whose object fills the table of the contract with the functions of the class.
class NativeInteropProvider {
  public:
    virtual ~NativeInteropProvider() = default;

    NativeInteropProvider(const NativeInteropProvider&) = delete;
    NativeInteropProvider& operator=(const NativeInteropProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] NativeInteropClient getClient() noexcept {
        return NativeInteropClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static NativeInteropProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<NativeInteropProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] NativeInteropClient getInner() const noexcept {
        return NativeInteropClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual NativeHandles getHandles() noexcept = 0;
    [[nodiscard]] virtual NativeInteropClient::Image getImage(std::uint64_t image) = 0;
    [[nodiscard]] virtual NativeInteropClient::Buffer getBuffer(std::uint64_t buffer) = 0;
    [[nodiscard]] virtual NativeInteropClient::Scope beginScope(std::span<const HaylenGpuNativeInteropUse> uses) = 0;
    virtual void endScope(std::span<const HaylenGpuNativeInteropUse> left) = 0;

  protected:
    NativeInteropProvider() = default;

  private:
    HaylenObject inner{};

    static void getHandlesEntry(void* self, HaylenGpuNativeHandles* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, NativeInteropClient::kName, "getHandles", {}}, [&]() noexcept { *result = NativeHandles::toC(static_cast<NativeInteropProvider*>(self)->getHandles()); });
    }

    static HaylenResult getImageEntry(void* self, uint64_t image, HaylenGpuNativeInteropImage* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeInteropClient::kName, "getImage", {}}, [&] { *result = NativeInteropClient::Image::toC(static_cast<NativeInteropProvider*>(self)->getImage(image)); });
    }

    static HaylenResult getBufferEntry(void* self, uint64_t buffer, HaylenGpuNativeInteropBuffer* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeInteropClient::kName, "getBuffer", {}}, [&] { *result = NativeInteropClient::Buffer::toC(static_cast<NativeInteropProvider*>(self)->getBuffer(buffer)); });
    }

    static HaylenResult beginScopeEntry(void* self, const HaylenGpuNativeInteropUse* uses, size_t usesCount, HaylenGpuNativeInteropScope* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeInteropClient::kName, "beginScope", {}}, [&] { *result = NativeInteropClient::Scope::toC(static_cast<NativeInteropProvider*>(self)->beginScope(usesCount == 0 ? std::span<const HaylenGpuNativeInteropUse>() : std::span<const HaylenGpuNativeInteropUse>(uses, usesCount))); });
    }

    static HaylenResult endScopeEntry(void* self, const HaylenGpuNativeInteropUse* left, size_t leftCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, NativeInteropClient::kName, "endScope", {}}, [&] { static_cast<NativeInteropProvider*>(self)->endScope(leftCount == 0 ? std::span<const HaylenGpuNativeInteropUse>() : std::span<const HaylenGpuNativeInteropUse>(left, leftCount)); });
    }

    [[nodiscard]] static const HaylenGpuNativeInteropTable& getTable() noexcept {
        static constexpr HaylenGpuNativeInteropTable table{.getHandles = &NativeInteropProvider::getHandlesEntry, .getImage = &NativeInteropProvider::getImageEntry, .getBuffer = &NativeInteropProvider::getBufferEntry, .beginScope = &NativeInteropProvider::beginScopeEntry, .endScope = &NativeInteropProvider::endScopeEntry};
        return table;
    }
};

} // namespace haylen::gpu
