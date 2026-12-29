// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `684e71b632701fdcc899eb986db57f6da2c679c2a9994d3bad59e89ff7f644d2`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/LayerClient.hpp"
#include "haylen/ui/SurfacesClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.Surfaces`, whose object fills the table of the contract with the functions of the class.
class SurfacesProvider {
  public:
    virtual ~SurfacesProvider() = default;

    SurfacesProvider(const SurfacesProvider&) = delete;
    SurfacesProvider& operator=(const SurfacesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SurfacesClient getClient() noexcept {
        return SurfacesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SurfacesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SurfacesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SurfacesClient getInner() const noexcept {
        return SurfacesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const SurfacesClient::Options& options) = 0;
    [[nodiscard]] virtual HaylenHandle createOnOutput(HaylenOwner owner, std::uint32_t output, const SurfacesClient::OutputOptions& options) = 0;
    virtual void reshape(HaylenHandle surface, const SurfacesClient::Options& options) = 0;
    [[nodiscard]] virtual SurfacesClient::Description describe(HaylenHandle surface) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle surface) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    [[nodiscard]] virtual HaylenHandle getTarget(HaylenHandle surface, HaylenOwner owner) = 0;
    virtual void setSharedTarget(HaylenHandle surface, HaylenHandle target) = 0;
    virtual void show(HaylenHandle surface) = 0;
    virtual void hide(HaylenHandle surface) = 0;
    virtual void focus(HaylenHandle surface) = 0;
    virtual void setScreenCorners(HaylenHandle surface, std::span<const HaylenVec2> corners) = 0;
    [[nodiscard]] virtual bool sendPointer(HaylenHandle surface, const LayerClient::Pointer& pointer) = 0;
    virtual void release(HaylenHandle surface) = 0;

  protected:
    SurfacesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenUiSurfacesOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SurfacesClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_UI_SURFACES_OPTIONS_TYPE, "haylen.ui.Surfaces.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SurfacesProvider*>(self)->getKnownChains(), SurfacesClient::kName, "create");
            *result = static_cast<SurfacesProvider*>(self)->create(owner, SurfacesClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult createOnOutputEntry(void* self, HaylenOwner owner, uint32_t output, const HaylenUiSurfacesOutputOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SurfacesClient::kName, "createOnOutput", {{options == nullptr ? nullptr : &options->header, HAYLEN_UI_SURFACES_OUTPUT_OPTIONS_TYPE, "haylen.ui.Surfaces.OutputOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SurfacesProvider*>(self)->getKnownChains(), SurfacesClient::kName, "createOnOutput");
            *result = static_cast<SurfacesProvider*>(self)->createOnOutput(owner, output, SurfacesClient::OutputOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult reshapeEntry(void* self, HaylenHandle surface, const HaylenUiSurfacesOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SurfacesClient::kName, "reshape", {{options == nullptr ? nullptr : &options->header, HAYLEN_UI_SURFACES_OPTIONS_TYPE, "haylen.ui.Surfaces.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SurfacesProvider*>(self)->getKnownChains(), SurfacesClient::kName, "reshape");
            static_cast<SurfacesProvider*>(self)->reshape(surface, SurfacesClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult describeEntry(void* self, HaylenHandle surface, HaylenUiSurfacesDescription* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SurfacesClient::kName, "describe", {}}, [&] { *result = SurfacesClient::Description::toC(static_cast<SurfacesProvider*>(self)->describe(surface)); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle surface, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SurfacesClient::kName, "getInstance", {}}, [&] { *result = static_cast<SurfacesProvider*>(self)->getInstance(surface); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SurfacesClient::kName, "fromInstance", {}}, [&] { *result = static_cast<SurfacesProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult getTargetEntry(void* self, HaylenHandle surface, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SurfacesClient::kName, "getTarget", {}}, [&] { *result = static_cast<SurfacesProvider*>(self)->getTarget(surface, owner); });
    }

    static HaylenResult setSharedTargetEntry(void* self, HaylenHandle surface, HaylenHandle target, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SurfacesClient::kName, "setSharedTarget", {}}, [&] { static_cast<SurfacesProvider*>(self)->setSharedTarget(surface, target); });
    }

    static HaylenResult showEntry(void* self, HaylenHandle surface, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SurfacesClient::kName, "show", {}}, [&] { static_cast<SurfacesProvider*>(self)->show(surface); });
    }

    static HaylenResult hideEntry(void* self, HaylenHandle surface, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SurfacesClient::kName, "hide", {}}, [&] { static_cast<SurfacesProvider*>(self)->hide(surface); });
    }

    static HaylenResult focusEntry(void* self, HaylenHandle surface, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SurfacesClient::kName, "focus", {}}, [&] { static_cast<SurfacesProvider*>(self)->focus(surface); });
    }

    static HaylenResult setScreenCornersEntry(void* self, HaylenHandle surface, const HaylenVec2* corners, size_t cornersCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SurfacesClient::kName, "setScreenCorners", {}}, [&] { static_cast<SurfacesProvider*>(self)->setScreenCorners(surface, cornersCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(corners, cornersCount)); });
    }

    static HaylenResult sendPointerEntry(void* self, HaylenHandle surface, const HaylenUiLayerPointer* pointer, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SurfacesClient::kName, "sendPointer", {{pointer == nullptr ? nullptr : &pointer->header, HAYLEN_UI_LAYER_POINTER_TYPE, "haylen.ui.Layer.Pointer"}}}, [&] {
            haylen::core::ContractChain::requireKnown(pointer->header.next, static_cast<SurfacesProvider*>(self)->getKnownChains(), SurfacesClient::kName, "sendPointer");
            *result = static_cast<SurfacesProvider*>(self)->sendPointer(surface, LayerClient::Pointer::fromC(*pointer));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle surface, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SurfacesClient::kName, "release", {}}, [&] { static_cast<SurfacesProvider*>(self)->release(surface); });
    }

    [[nodiscard]] static const HaylenUiSurfacesTable& getTable() noexcept {
        static constexpr HaylenUiSurfacesTable table{.create = &SurfacesProvider::createEntry, .createOnOutput = &SurfacesProvider::createOnOutputEntry, .reshape = &SurfacesProvider::reshapeEntry, .describe = &SurfacesProvider::describeEntry, .getInstance = &SurfacesProvider::getInstanceEntry, .fromInstance = &SurfacesProvider::fromInstanceEntry, .getTarget = &SurfacesProvider::getTargetEntry, .setSharedTarget = &SurfacesProvider::setSharedTargetEntry, .show = &SurfacesProvider::showEntry, .hide = &SurfacesProvider::hideEntry, .focus = &SurfacesProvider::focusEntry, .setScreenCorners = &SurfacesProvider::setScreenCornersEntry, .sendPointer = &SurfacesProvider::sendPointerEntry, .release = &SurfacesProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::ui
