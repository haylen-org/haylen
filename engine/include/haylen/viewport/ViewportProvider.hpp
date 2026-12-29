// The command "haylen engine contract" generates this file from `engine/contract/viewport.json`, and the digest of the rest of the file is `536b0d2ea601525b6329c8fa8c044ee4c401ebba8425e38928626d1f871280e5`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/viewport/ScalingPolicy.hpp"
#include "haylen/viewport/ViewportClient.hpp"

namespace haylen::viewport {

// The base of an implementation of `haylen.viewport.Viewport`, whose object fills the table of the contract with the functions of the class.
class ViewportProvider {
  public:
    virtual ~ViewportProvider() = default;

    ViewportProvider(const ViewportProvider&) = delete;
    ViewportProvider& operator=(const ViewportProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ViewportClient getClient() noexcept {
        return ViewportClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ViewportProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ViewportProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ViewportClient getInner() const noexcept {
        return ViewportClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual ViewportClient::Mapping getMapping() noexcept = 0;
    virtual void setScaling(ScalingPolicy scaling) = 0;
    virtual void setDesignSize(haylen::math::Vec2 size) = 0;
    [[nodiscard]] virtual haylen::math::Vec2 toDesign(haylen::math::Vec2 point) noexcept = 0;
    [[nodiscard]] virtual haylen::math::Vec2 toFramebuffer(haylen::math::Vec2 point) noexcept = 0;

  protected:
    ViewportProvider() = default;

  private:
    HaylenObject inner{};

    static void getMappingEntry(void* self, HaylenViewportViewportMapping* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ViewportClient::kName, "getMapping", {}}, [&]() noexcept { *result = ViewportClient::Mapping::toC(static_cast<ViewportProvider*>(self)->getMapping()); });
    }

    static HaylenResult setScalingEntry(void* self, uint32_t scaling, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ViewportClient::kName, "setScaling", {}}, [&] { static_cast<ViewportProvider*>(self)->setScaling(static_cast<ScalingPolicy>(scaling)); });
    }

    static HaylenResult setDesignSizeEntry(void* self, HaylenVec2 size, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ViewportClient::kName, "setDesignSize", {}}, [&] { static_cast<ViewportProvider*>(self)->setDesignSize(haylen::core::ContractValues::fromC(size)); });
    }

    static HaylenVec2 toDesignEntry(void* self, HaylenVec2 point) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ViewportClient::kName, "toDesign", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<ViewportProvider*>(self)->toDesign(haylen::core::ContractValues::fromC(point))); });
    }

    static HaylenVec2 toFramebufferEntry(void* self, HaylenVec2 point) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ViewportClient::kName, "toFramebuffer", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<ViewportProvider*>(self)->toFramebuffer(haylen::core::ContractValues::fromC(point))); });
    }

    [[nodiscard]] static const HaylenViewportViewportTable& getTable() noexcept {
        static constexpr HaylenViewportViewportTable table{.getMapping = &ViewportProvider::getMappingEntry, .setScaling = &ViewportProvider::setScalingEntry, .setDesignSize = &ViewportProvider::setDesignSizeEntry, .toDesign = &ViewportProvider::toDesignEntry, .toFramebuffer = &ViewportProvider::toFramebufferEntry};
        return table;
    }
};

} // namespace haylen::viewport
