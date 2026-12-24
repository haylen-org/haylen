// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `b59f6c4c5262c458f24d7207f1b714adbbe1282c7ebe2dd72c907c619c366b3c`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/graphics/EffectImages3DClient.hpp"
#include "haylen/3d/graphics/ViewEffect3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.ViewEffect3D`, whose object fills the table of the contract with the functions of the class.
class ViewEffect3DProvider {
  public:
    virtual ~ViewEffect3DProvider() = default;

    ViewEffect3DProvider(const ViewEffect3DProvider&) = delete;
    ViewEffect3DProvider& operator=(const ViewEffect3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ViewEffect3DClient getClient() noexcept {
        return ViewEffect3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ViewEffect3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ViewEffect3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual ViewEffect3DClient::Support getSupport(ViewEffect3DClient::Tier /*tier*/) {
        return {};
    }
    [[nodiscard]] virtual ViewEffect3DClient::Needs getNeeds(ViewEffect3DClient::Tier /*tier*/) {
        return {};
    }
    [[nodiscard]] virtual ViewEffect3DClient::Outputs getOutputs(ViewEffect3DClient::Tier tier) = 0;
    [[nodiscard]] virtual bool render(const ViewEffect3DClient::Frame& frame) = 0;
    virtual void listTileChanges(std::uint32_t /*reach*/, HaylenSink /*changes*/) {}

  protected:
    ViewEffect3DProvider() = default;

  private:
    static HaylenResult getSupportEntry(void* self, uint32_t tier, HaylenGraphics3DViewEffect3DSupport* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ViewEffect3DClient::kName, "getSupport", {}}, [&] { *result = ViewEffect3DClient::Support::toC(static_cast<ViewEffect3DProvider*>(self)->getSupport(static_cast<ViewEffect3DClient::Tier>(tier))); });
    }

    static HaylenResult getNeedsEntry(void* self, uint32_t tier, HaylenGraphics3DViewEffect3DNeeds* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ViewEffect3DClient::kName, "getNeeds", {}}, [&] { *result = ViewEffect3DClient::Needs::toC(static_cast<ViewEffect3DProvider*>(self)->getNeeds(static_cast<ViewEffect3DClient::Tier>(tier))); });
    }

    static HaylenResult getOutputsEntry(void* self, uint32_t tier, HaylenGraphics3DViewEffect3DOutputs* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ViewEffect3DClient::kName, "getOutputs", {}}, [&] { *result = ViewEffect3DClient::Outputs::toC(static_cast<ViewEffect3DProvider*>(self)->getOutputs(static_cast<ViewEffect3DClient::Tier>(tier))); });
    }

    static HaylenResult renderEntry(void* self, const HaylenGraphics3DViewEffect3DFrame* frame, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ViewEffect3DClient::kName, "render", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_GRAPHICS3D_VIEW_EFFECT3D_FRAME_TYPE, "haylen.graphics3d.ViewEffect3D.Frame"}}}, [&] {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<ViewEffect3DProvider*>(self)->getKnownChains(), ViewEffect3DClient::kName, "render");
            haylen::core::ContractArguments::require(frame->images, ViewEffect3DClient::kName, "render", "frame.images");
            *result = static_cast<ViewEffect3DProvider*>(self)->render(ViewEffect3DClient::Frame::fromC(*frame));
        });
        // clang-format on
    }

    static HaylenResult listTileChangesEntry(void* self, uint32_t reach, HaylenSink changes, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ViewEffect3DClient::kName, "listTileChanges", {}}, [&] { static_cast<ViewEffect3DProvider*>(self)->listTileChanges(reach, changes); });
    }

    [[nodiscard]] static const HaylenGraphics3DViewEffect3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DViewEffect3DTable table{.getSupport = &ViewEffect3DProvider::getSupportEntry, .getNeeds = &ViewEffect3DProvider::getNeedsEntry, .getOutputs = &ViewEffect3DProvider::getOutputsEntry, .render = &ViewEffect3DProvider::renderEntry, .listTileChanges = &ViewEffect3DProvider::listTileChangesEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
