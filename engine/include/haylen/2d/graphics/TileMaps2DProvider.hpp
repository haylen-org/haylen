// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `894327e94be29e8349b44f6dc60de5f1c5766ac5459ef081c38939ebd105deb1`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/graphics/TileMaps2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::graphics2d {

// The base of an implementation of `haylen.graphics2d.TileMaps2D`, whose object fills the table of the contract with the functions of the class.
class TileMaps2DProvider {
  public:
    virtual ~TileMaps2DProvider() = default;

    TileMaps2DProvider(const TileMaps2DProvider&) = delete;
    TileMaps2DProvider& operator=(const TileMaps2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TileMaps2DClient getClient() noexcept {
        return TileMaps2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TileMaps2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TileMaps2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] TileMaps2DClient getInner() const noexcept {
        return TileMaps2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const TileMaps2DClient::Options& options) = 0;
    virtual void update(HaylenHandle drawing, float seconds) = 0;
    virtual void draw(HaylenHandle drawing, const TileMaps2DClient::Draw& options) = 0;
    virtual void release(HaylenHandle drawing) = 0;

  protected:
    TileMaps2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenGraphics2DTileMaps2DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileMaps2DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS2D_TILE_MAPS2D_OPTIONS_TYPE, "haylen.graphics2d.TileMaps2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<TileMaps2DProvider*>(self)->getKnownChains(), TileMaps2DClient::kName, "create");
            *result = static_cast<TileMaps2DProvider*>(self)->create(owner, TileMaps2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult updateEntry(void* self, HaylenHandle drawing, float seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileMaps2DClient::kName, "update", {}}, [&] { static_cast<TileMaps2DProvider*>(self)->update(drawing, seconds); });
    }

    static HaylenResult drawEntry(void* self, HaylenHandle drawing, const HaylenGraphics2DTileMaps2DDraw* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileMaps2DClient::kName, "draw", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS2D_TILE_MAPS2D_DRAW_TYPE, "haylen.graphics2d.TileMaps2D.Draw"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<TileMaps2DProvider*>(self)->getKnownChains(), TileMaps2DClient::kName, "draw");
            static_cast<TileMaps2DProvider*>(self)->draw(drawing, TileMaps2DClient::Draw::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle drawing, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TileMaps2DClient::kName, "release", {}}, [&] { static_cast<TileMaps2DProvider*>(self)->release(drawing); });
    }

    [[nodiscard]] static const HaylenGraphics2DTileMaps2DTable& getTable() noexcept {
        static constexpr HaylenGraphics2DTileMaps2DTable table{.create = &TileMaps2DProvider::createEntry, .update = &TileMaps2DProvider::updateEntry, .draw = &TileMaps2DProvider::drawEntry, .release = &TileMaps2DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::graphics2d
