// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `f3da2a075139a295769f91f8e17a209123c9f3cc1bbd7048cb1c04ec3d8cfad2`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/graphics/FrameSourceClient.hpp"

namespace haylen::graphics {

// The base of an implementation of `haylen.graphics.FrameSource`, whose object fills the table of the contract with the functions of the class.
class FrameSourceProvider {
  public:
    virtual ~FrameSourceProvider() = default;

    FrameSourceProvider(const FrameSourceProvider&) = delete;
    FrameSourceProvider& operator=(const FrameSourceProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FrameSourceClient getClient() noexcept {
        return FrameSourceClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static FrameSourceProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<FrameSourceProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void beginFrame(const FrameSourceClient::Frame& /*frame*/) {}
    virtual void closeEntry() {}
    virtual void prepare() {}
    virtual void upload() {}
    [[nodiscard]] virtual bool readsScreen() noexcept {
        return false;
    }
    [[nodiscard]] virtual bool usesWindowDepth() noexcept {
        return true;
    }
    virtual void renderOffscreen(std::uint64_t /*entry*/) {}
    virtual void composite(std::uint64_t entry, const FrameSourceClient::Pass& pass) = 0;
    virtual void endFrame() noexcept {}
    [[nodiscard]] virtual FrameSourceClient::Stats getStats() noexcept {
        return {};
    }

  protected:
    FrameSourceProvider() = default;

  private:
    static HaylenResult beginFrameEntry(void* self, const HaylenGraphicsFrameSourceFrame* frame, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FrameSourceClient::kName, "beginFrame", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_GRAPHICS_FRAME_SOURCE_FRAME_TYPE, "haylen.graphics.FrameSource.Frame"}}}, [&] {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<FrameSourceProvider*>(self)->getKnownChains(), FrameSourceClient::kName, "beginFrame");
            static_cast<FrameSourceProvider*>(self)->beginFrame(FrameSourceClient::Frame::fromC(*frame));
        });
        // clang-format on
    }

    static HaylenResult closeEntryEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FrameSourceClient::kName, "closeEntry", {}}, [&] { static_cast<FrameSourceProvider*>(self)->closeEntry(); });
    }

    static HaylenResult prepareEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FrameSourceClient::kName, "prepare", {}}, [&] { static_cast<FrameSourceProvider*>(self)->prepare(); });
    }

    static HaylenResult uploadEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FrameSourceClient::kName, "upload", {}}, [&] { static_cast<FrameSourceProvider*>(self)->upload(); });
    }

    static bool readsScreenEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, FrameSourceClient::kName, "readsScreen", {}}, [&]() noexcept { return static_cast<FrameSourceProvider*>(self)->readsScreen(); });
    }

    static bool usesWindowDepthEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, FrameSourceClient::kName, "usesWindowDepth", {}}, [&]() noexcept { return static_cast<FrameSourceProvider*>(self)->usesWindowDepth(); });
    }

    static HaylenResult renderOffscreenEntry(void* self, uint64_t entry, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FrameSourceClient::kName, "renderOffscreen", {}}, [&] { static_cast<FrameSourceProvider*>(self)->renderOffscreen(entry); });
    }

    static HaylenResult compositeEntry(void* self, uint64_t entry, const HaylenGraphicsFrameSourcePass* pass, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FrameSourceClient::kName, "composite", {{pass == nullptr ? nullptr : &pass->header, HAYLEN_GRAPHICS_FRAME_SOURCE_PASS_TYPE, "haylen.graphics.FrameSource.Pass"}}}, [&] {
            haylen::core::ContractChain::requireKnown(pass->header.next, static_cast<FrameSourceProvider*>(self)->getKnownChains(), FrameSourceClient::kName, "composite");
            static_cast<FrameSourceProvider*>(self)->composite(entry, FrameSourceClient::Pass::fromC(*pass));
        });
        // clang-format on
    }

    static void endFrameEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, FrameSourceClient::kName, "endFrame", {}}, [&]() noexcept { static_cast<FrameSourceProvider*>(self)->endFrame(); });
    }

    static void getStatsEntry(void* self, HaylenGraphicsFrameSourceStats* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, FrameSourceClient::kName, "getStats", {}}, [&]() noexcept { *result = FrameSourceClient::Stats::toC(static_cast<FrameSourceProvider*>(self)->getStats()); });
    }

    [[nodiscard]] static const HaylenGraphicsFrameSourceTable& getTable() noexcept {
        static constexpr HaylenGraphicsFrameSourceTable table{.beginFrame = &FrameSourceProvider::beginFrameEntry, .closeEntry = &FrameSourceProvider::closeEntryEntry, .prepare = &FrameSourceProvider::prepareEntry, .upload = &FrameSourceProvider::uploadEntry, .readsScreen = &FrameSourceProvider::readsScreenEntry, .usesWindowDepth = &FrameSourceProvider::usesWindowDepthEntry, .renderOffscreen = &FrameSourceProvider::renderOffscreenEntry, .composite = &FrameSourceProvider::compositeEntry, .endFrame = &FrameSourceProvider::endFrameEntry, .getStats = &FrameSourceProvider::getStatsEntry};
        return table;
    }
};

} // namespace haylen::graphics
