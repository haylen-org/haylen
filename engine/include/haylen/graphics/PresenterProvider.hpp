// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `973792179539d2bb450479e2362235f20713603d8fed6131df0bbf89cf27b674`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/graphics/PresenterClient.hpp"

namespace haylen::graphics {

// The base of an implementation of `haylen.graphics.Presenter`, whose object fills the table of the contract with the functions of the class.
class PresenterProvider {
  public:
    virtual ~PresenterProvider() = default;

    PresenterProvider(const PresenterProvider&) = delete;
    PresenterProvider& operator=(const PresenterProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PresenterClient getClient() noexcept {
        return PresenterClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PresenterProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PresenterProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] PresenterClient getInner() const noexcept {
        return PresenterClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual PresenterClient::Needs getNeeds() noexcept = 0;
    virtual void mark(PresenterClient::FrameMarker marker, std::uint64_t frame) noexcept = 0;
    virtual void beforeInputSample(std::uint64_t frame) = 0;
    virtual void present(const PresenterClient::Frame& frame) = 0;
    virtual void presentImage(std::uint64_t image, std::int32_t surface) = 0;

  protected:
    PresenterProvider() = default;

  private:
    HaylenObject inner{};

    static void getNeedsEntry(void* self, HaylenGraphicsPresenterNeeds* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, PresenterClient::kName, "getNeeds", {}}, [&]() noexcept { *result = PresenterClient::Needs::toC(static_cast<PresenterProvider*>(self)->getNeeds()); });
    }

    static void markEntry(void* self, uint32_t marker, uint64_t frame) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, PresenterClient::kName, "mark", {}}, [&]() noexcept { static_cast<PresenterProvider*>(self)->mark(static_cast<PresenterClient::FrameMarker>(marker), frame); });
    }

    static HaylenResult beforeInputSampleEntry(void* self, uint64_t frame, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PresenterClient::kName, "beforeInputSample", {}}, [&] { static_cast<PresenterProvider*>(self)->beforeInputSample(frame); });
    }

    static HaylenResult presentEntry(void* self, const HaylenGraphicsPresenterFrame* frame, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PresenterClient::kName, "present", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_GRAPHICS_PRESENTER_FRAME_TYPE, "haylen.graphics.Presenter.Frame"}}}, [&] {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<PresenterProvider*>(self)->getKnownChains(), PresenterClient::kName, "present");
            static_cast<PresenterProvider*>(self)->present(PresenterClient::Frame::fromC(*frame));
        });
        // clang-format on
    }

    static HaylenResult presentImageEntry(void* self, uint64_t image, int32_t surface, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PresenterClient::kName, "presentImage", {}}, [&] { static_cast<PresenterProvider*>(self)->presentImage(image, surface); });
    }

    [[nodiscard]] static const HaylenGraphicsPresenterTable& getTable() noexcept {
        static constexpr HaylenGraphicsPresenterTable table{.getNeeds = &PresenterProvider::getNeedsEntry, .mark = &PresenterProvider::markEntry, .beforeInputSample = &PresenterProvider::beforeInputSampleEntry, .present = &PresenterProvider::presentEntry, .presentImage = &PresenterProvider::presentImageEntry};
        return table;
    }
};

} // namespace haylen::graphics
