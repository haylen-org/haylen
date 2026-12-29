// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `e7d72ef23e1cfb031997ad3fb80c586112630dc9eab50bf7b1f4815fcdb87125`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/physics/Shapes2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::physics2d {

// The base of an implementation of `haylen.physics2d.Shapes2D`, whose object fills the table of the contract with the functions of the class.
class Shapes2DProvider {
  public:
    virtual ~Shapes2DProvider() = default;

    Shapes2DProvider(const Shapes2DProvider&) = delete;
    Shapes2DProvider& operator=(const Shapes2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Shapes2DClient getClient() noexcept {
        return Shapes2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Shapes2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Shapes2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Shapes2DClient getInner() const noexcept {
        return Shapes2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Shapes2DClient::Options& options) = 0;
    virtual void release(HaylenHandle shape) = 0;
    [[nodiscard]] virtual Shapes2DClient::Shape getShape(HaylenHandle shape) = 0;
    virtual void readPoints(HaylenHandle shape, HaylenSink points) = 0;
    virtual void readPiece(HaylenHandle shape, std::uint32_t piece, HaylenSink points) = 0;
    [[nodiscard]] virtual Shapes2DClient::Child getChild(HaylenHandle shape, std::uint32_t index) = 0;

  protected:
    Shapes2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenPhysics2DShapes2DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Shapes2DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_SHAPES2D_OPTIONS_TYPE, "haylen.physics2d.Shapes2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Shapes2DProvider*>(self)->getKnownChains(), Shapes2DClient::kName, "create");
            *result = static_cast<Shapes2DProvider*>(self)->create(owner, Shapes2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle shape, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Shapes2DClient::kName, "release", {}}, [&] { static_cast<Shapes2DProvider*>(self)->release(shape); });
    }

    static HaylenResult getShapeEntry(void* self, HaylenHandle shape, HaylenPhysics2DShapes2DShape* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = Shapes2DClient::Shape::toC(static_cast<Shapes2DProvider*>(self)->getShape(shape)); });
    }

    static HaylenResult readPointsEntry(void* self, HaylenHandle shape, HaylenSink points, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<Shapes2DProvider*>(self)->readPoints(shape, points); });
    }

    static HaylenResult readPieceEntry(void* self, HaylenHandle shape, uint32_t piece, HaylenSink points, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<Shapes2DProvider*>(self)->readPiece(shape, piece, points); });
    }

    static HaylenResult getChildEntry(void* self, HaylenHandle shape, uint32_t index, HaylenPhysics2DShapes2DChild* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = Shapes2DClient::Child::toC(static_cast<Shapes2DProvider*>(self)->getChild(shape, index)); });
    }

    [[nodiscard]] static const HaylenPhysics2DShapes2DTable& getTable() noexcept {
        static constexpr HaylenPhysics2DShapes2DTable table{.create = &Shapes2DProvider::createEntry, .release = &Shapes2DProvider::releaseEntry, .getShape = &Shapes2DProvider::getShapeEntry, .readPoints = &Shapes2DProvider::readPointsEntry, .readPiece = &Shapes2DProvider::readPieceEntry, .getChild = &Shapes2DProvider::getChildEntry};
        return table;
    }
};

} // namespace haylen::physics2d
