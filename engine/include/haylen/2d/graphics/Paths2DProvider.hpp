// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `1e64aaf43957c20f1a73a674bc705eeb45a8badaa9efefe33e8ddf2180f821a4`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/graphics/Paths2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics2d {

// The base of an implementation of `haylen.graphics2d.Paths2D`, whose object fills the table of the contract with the functions of the class.
class Paths2DProvider {
  public:
    virtual ~Paths2DProvider() = default;

    Paths2DProvider(const Paths2DProvider&) = delete;
    Paths2DProvider& operator=(const Paths2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Paths2DClient getClient() noexcept {
        return Paths2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Paths2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Paths2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Paths2DClient getInner() const noexcept {
        return Paths2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Paths2DClient::Commands& options) = 0;
    virtual void release(HaylenHandle path) = 0;
    virtual void setCommands(HaylenHandle path, const Paths2DClient::Commands& commands) = 0;
    virtual void trace(HaylenHandle path, HaylenHandle shape, haylen::math::Rect2D area) = 0;
    [[nodiscard]] virtual haylen::math::Rect2D getBounds(HaylenHandle path) = 0;
    virtual void readOutlines(HaylenHandle path, float tolerance, HaylenSink outlines) = 0;

  protected:
    Paths2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenGraphics2DPaths2DCommands* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Paths2DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS2D_PATHS2D_COMMANDS_TYPE, "haylen.graphics2d.Paths2D.Commands"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Paths2DProvider*>(self)->getKnownChains(), Paths2DClient::kName, "create");
            *result = static_cast<Paths2DProvider*>(self)->create(owner, Paths2DClient::Commands::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle path, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Paths2DClient::kName, "release", {}}, [&] { static_cast<Paths2DProvider*>(self)->release(path); });
    }

    static HaylenResult setCommandsEntry(void* self, HaylenHandle path, const HaylenGraphics2DPaths2DCommands* commands, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Paths2DClient::kName, "setCommands", {{commands == nullptr ? nullptr : &commands->header, HAYLEN_GRAPHICS2D_PATHS2D_COMMANDS_TYPE, "haylen.graphics2d.Paths2D.Commands"}}}, [&] {
            haylen::core::ContractChain::requireKnown(commands->header.next, static_cast<Paths2DProvider*>(self)->getKnownChains(), Paths2DClient::kName, "setCommands");
            static_cast<Paths2DProvider*>(self)->setCommands(path, Paths2DClient::Commands::fromC(*commands));
        });
        // clang-format on
    }

    static HaylenResult traceEntry(void* self, HaylenHandle path, HaylenHandle shape, HaylenRect area, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Paths2DClient::kName, "trace", {}}, [&] { static_cast<Paths2DProvider*>(self)->trace(path, shape, haylen::core::ContractValues::fromC(area)); });
    }

    static HaylenResult getBoundsEntry(void* self, HaylenHandle path, HaylenRect* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Paths2DClient::kName, "getBounds", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<Paths2DProvider*>(self)->getBounds(path)); });
    }

    static HaylenResult readOutlinesEntry(void* self, HaylenHandle path, float tolerance, HaylenSink outlines, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Paths2DClient::kName, "readOutlines", {}}, [&] { static_cast<Paths2DProvider*>(self)->readOutlines(path, tolerance, outlines); });
    }

    [[nodiscard]] static const HaylenGraphics2DPaths2DTable& getTable() noexcept {
        static constexpr HaylenGraphics2DPaths2DTable table{.create = &Paths2DProvider::createEntry, .release = &Paths2DProvider::releaseEntry, .setCommands = &Paths2DProvider::setCommandsEntry, .trace = &Paths2DProvider::traceEntry, .getBounds = &Paths2DProvider::getBoundsEntry, .readOutlines = &Paths2DProvider::readOutlinesEntry};
        return table;
    }
};

} // namespace haylen::graphics2d
