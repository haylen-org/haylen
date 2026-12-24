// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `fc97a3325c56e57606eb816c0294fcf09741f048fb343d8a096fd405b1cfd43e`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/graphics/Antialiasing3DClient.hpp"
#include "haylen/3d/graphics/EffectImages3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.Antialiasing3D`, whose object fills the table of the contract with the functions of the class.
class Antialiasing3DProvider {
  public:
    virtual ~Antialiasing3DProvider() = default;

    Antialiasing3DProvider(const Antialiasing3DProvider&) = delete;
    Antialiasing3DProvider& operator=(const Antialiasing3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Antialiasing3DClient getClient() noexcept {
        return Antialiasing3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Antialiasing3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Antialiasing3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual Antialiasing3DClient::Needs getNeeds() = 0;
    [[nodiscard]] virtual haylen::math::Vec2 getJitter(std::uint64_t /*frame*/, float /*enlargement*/) {
        return {};
    }
    [[nodiscard]] virtual Antialiasing3DClient::Result render(const Antialiasing3DClient::Frame& frame) = 0;

  protected:
    Antialiasing3DProvider() = default;

  private:
    static HaylenResult getNeedsEntry(void* self, HaylenGraphics3DAntialiasing3DNeeds* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Antialiasing3DClient::kName, "getNeeds", {}}, [&] { *result = Antialiasing3DClient::Needs::toC(static_cast<Antialiasing3DProvider*>(self)->getNeeds()); });
    }

    static HaylenResult getJitterEntry(void* self, uint64_t frame, float enlargement, HaylenVec2* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Antialiasing3DClient::kName, "getJitter", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Antialiasing3DProvider*>(self)->getJitter(frame, enlargement)); });
    }

    static HaylenResult renderEntry(void* self, const HaylenGraphics3DAntialiasing3DFrame* frame, HaylenGraphics3DAntialiasing3DResult* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Antialiasing3DClient::kName, "render", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_GRAPHICS3D_ANTIALIASING3D_FRAME_TYPE, "haylen.graphics3d.Antialiasing3D.Frame"}}}, [&] {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<Antialiasing3DProvider*>(self)->getKnownChains(), Antialiasing3DClient::kName, "render");
            haylen::core::ContractArguments::require(frame->images, Antialiasing3DClient::kName, "render", "frame.images");
            *result = Antialiasing3DClient::Result::toC(static_cast<Antialiasing3DProvider*>(self)->render(Antialiasing3DClient::Frame::fromC(*frame)));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenGraphics3DAntialiasing3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DAntialiasing3DTable table{.getNeeds = &Antialiasing3DProvider::getNeedsEntry, .getJitter = &Antialiasing3DProvider::getJitterEntry, .render = &Antialiasing3DProvider::renderEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
