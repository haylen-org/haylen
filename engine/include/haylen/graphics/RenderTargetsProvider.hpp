// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `f3106755edf6035f2ea9953aba265235cb10fdae71f38b13667e55ada70299c8`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/graphics/RenderTargetsClient.hpp"

namespace haylen::graphics {

// The base of an implementation of `haylen.graphics.RenderTargets`, whose object fills the table of the contract with the functions of the class.
class RenderTargetsProvider {
  public:
    virtual ~RenderTargetsProvider() = default;

    RenderTargetsProvider(const RenderTargetsProvider&) = delete;
    RenderTargetsProvider& operator=(const RenderTargetsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] RenderTargetsClient getClient() noexcept {
        return RenderTargetsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static RenderTargetsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<RenderTargetsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] RenderTargetsClient getInner() const noexcept {
        return RenderTargetsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const RenderTargetsClient::Options& options) = 0;
    [[nodiscard]] virtual HaylenHandle importImages(HaylenOwner owner, const RenderTargetsClient::External& images) = 0;
    [[nodiscard]] virtual HaylenHandle getTexture(HaylenHandle target, std::uint32_t color, HaylenOwner owner) = 0;
    [[nodiscard]] virtual HaylenHandle getDepthTexture(HaylenHandle target, HaylenOwner owner) = 0;
    virtual void generateMipmaps(HaylenHandle target) = 0;
    [[nodiscard]] virtual RenderTargetsClient::Description describe(HaylenHandle target) = 0;
    [[nodiscard]] virtual std::uint64_t getGpuImage(HaylenHandle target, std::uint32_t color) = 0;
    [[nodiscard]] virtual std::uint64_t getColorAttachment(HaylenHandle target, std::uint32_t color) = 0;
    [[nodiscard]] virtual std::uint64_t getDepthAttachment(HaylenHandle target) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle target) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle target) = 0;

  protected:
    RenderTargetsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenGraphicsRenderTargetsOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderTargetsClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS_RENDER_TARGETS_OPTIONS_TYPE, "haylen.graphics.RenderTargets.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<RenderTargetsProvider*>(self)->getKnownChains(), RenderTargetsClient::kName, "create");
            *result = static_cast<RenderTargetsProvider*>(self)->create(owner, RenderTargetsClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult importImagesEntry(void* self, HaylenOwner owner, const HaylenGraphicsRenderTargetsExternal* images, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderTargetsClient::kName, "importImages", {{images == nullptr ? nullptr : &images->header, HAYLEN_GRAPHICS_RENDER_TARGETS_EXTERNAL_TYPE, "haylen.graphics.RenderTargets.External"}}}, [&] {
            haylen::core::ContractChain::requireKnown(images->header.next, static_cast<RenderTargetsProvider*>(self)->getKnownChains(), RenderTargetsClient::kName, "importImages");
            *result = static_cast<RenderTargetsProvider*>(self)->importImages(owner, RenderTargetsClient::External::fromC(*images));
        });
        // clang-format on
    }

    static HaylenResult getTextureEntry(void* self, HaylenHandle target, uint32_t color, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderTargetsClient::kName, "getTexture", {}}, [&] { *result = static_cast<RenderTargetsProvider*>(self)->getTexture(target, color, owner); });
    }

    static HaylenResult getDepthTextureEntry(void* self, HaylenHandle target, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderTargetsClient::kName, "getDepthTexture", {}}, [&] { *result = static_cast<RenderTargetsProvider*>(self)->getDepthTexture(target, owner); });
    }

    static HaylenResult generateMipmapsEntry(void* self, HaylenHandle target, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderTargetsClient::kName, "generateMipmaps", {}}, [&] { static_cast<RenderTargetsProvider*>(self)->generateMipmaps(target); });
    }

    static HaylenResult describeEntry(void* self, HaylenHandle target, HaylenGraphicsRenderTargetsDescription* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderTargetsClient::kName, "describe", {}}, [&] { *result = RenderTargetsClient::Description::toC(static_cast<RenderTargetsProvider*>(self)->describe(target)); });
    }

    static HaylenResult getGpuImageEntry(void* self, HaylenHandle target, uint32_t color, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderTargetsClient::kName, "getGpuImage", {}}, [&] { *result = static_cast<RenderTargetsProvider*>(self)->getGpuImage(target, color); });
    }

    static HaylenResult getColorAttachmentEntry(void* self, HaylenHandle target, uint32_t color, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderTargetsClient::kName, "getColorAttachment", {}}, [&] { *result = static_cast<RenderTargetsProvider*>(self)->getColorAttachment(target, color); });
    }

    static HaylenResult getDepthAttachmentEntry(void* self, HaylenHandle target, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderTargetsClient::kName, "getDepthAttachment", {}}, [&] { *result = static_cast<RenderTargetsProvider*>(self)->getDepthAttachment(target); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle target, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderTargetsClient::kName, "getInstance", {}}, [&] { *result = static_cast<RenderTargetsProvider*>(self)->getInstance(target); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderTargetsClient::kName, "fromInstance", {}}, [&] { *result = static_cast<RenderTargetsProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle target, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, RenderTargetsClient::kName, "release", {}}, [&] { static_cast<RenderTargetsProvider*>(self)->release(target); });
    }

    [[nodiscard]] static const HaylenGraphicsRenderTargetsTable& getTable() noexcept {
        static constexpr HaylenGraphicsRenderTargetsTable table{.create = &RenderTargetsProvider::createEntry, .importImages = &RenderTargetsProvider::importImagesEntry, .getTexture = &RenderTargetsProvider::getTextureEntry, .getDepthTexture = &RenderTargetsProvider::getDepthTextureEntry, .generateMipmaps = &RenderTargetsProvider::generateMipmapsEntry, .describe = &RenderTargetsProvider::describeEntry, .getGpuImage = &RenderTargetsProvider::getGpuImageEntry, .getColorAttachment = &RenderTargetsProvider::getColorAttachmentEntry, .getDepthAttachment = &RenderTargetsProvider::getDepthAttachmentEntry, .getInstance = &RenderTargetsProvider::getInstanceEntry, .fromInstance = &RenderTargetsProvider::fromInstanceEntry, .release = &RenderTargetsProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::graphics
