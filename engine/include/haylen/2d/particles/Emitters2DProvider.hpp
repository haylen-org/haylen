// The command "haylen engine contract" generates this file from `engine/contract/particles2d.json`, and the digest of the rest of the file is `6387f349a4b6e795f38b392d90a74767edcfa3fb25987e04240f8ae2442cd7d9`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/particles/Emitters2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::particles2d {

// The base of an implementation of `haylen.particles2d.Emitters2D`, whose object fills the table of the contract with the functions of the class.
class Emitters2DProvider {
  public:
    virtual ~Emitters2DProvider() = default;

    Emitters2DProvider(const Emitters2DProvider&) = delete;
    Emitters2DProvider& operator=(const Emitters2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Emitters2DClient getClient() noexcept {
        return Emitters2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Emitters2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Emitters2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Emitters2DClient getInner() const noexcept {
        return Emitters2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void setEffect(std::uint64_t tree, std::uint64_t node, HaylenInstance effect) = 0;
    virtual void burst(std::uint64_t tree, std::uint64_t node, std::string_view emitter, std::uint32_t count) = 0;
    virtual void start(std::uint64_t tree, std::uint64_t node, std::string_view emitter) = 0;
    virtual void stop(std::uint64_t tree, std::uint64_t node, std::string_view emitter) = 0;
    virtual void restart(std::uint64_t tree, std::uint64_t node, std::string_view emitter) = 0;
    virtual void clear(std::uint64_t tree, std::uint64_t node, std::string_view emitter) = 0;
    [[nodiscard]] virtual Emitters2DClient::Facts getFacts(std::uint64_t tree, std::uint64_t node, std::string_view emitter) = 0;

  protected:
    Emitters2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult setEffectEntry(void* self, uint64_t tree, uint64_t node, HaylenInstance effect, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Emitters2DClient::kName, "setEffect", {}}, [&] { static_cast<Emitters2DProvider*>(self)->setEffect(tree, node, effect); });
    }

    static HaylenResult burstEntry(void* self, uint64_t tree, uint64_t node, HaylenString emitter, uint32_t count, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Emitters2DClient::kName, "burst", {}}, [&] { static_cast<Emitters2DProvider*>(self)->burst(tree, node, haylen::core::ContractValues::fromC(emitter), count); });
    }

    static HaylenResult startEntry(void* self, uint64_t tree, uint64_t node, HaylenString emitter, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Emitters2DClient::kName, "start", {}}, [&] { static_cast<Emitters2DProvider*>(self)->start(tree, node, haylen::core::ContractValues::fromC(emitter)); });
    }

    static HaylenResult stopEntry(void* self, uint64_t tree, uint64_t node, HaylenString emitter, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Emitters2DClient::kName, "stop", {}}, [&] { static_cast<Emitters2DProvider*>(self)->stop(tree, node, haylen::core::ContractValues::fromC(emitter)); });
    }

    static HaylenResult restartEntry(void* self, uint64_t tree, uint64_t node, HaylenString emitter, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Emitters2DClient::kName, "restart", {}}, [&] { static_cast<Emitters2DProvider*>(self)->restart(tree, node, haylen::core::ContractValues::fromC(emitter)); });
    }

    static HaylenResult clearEntry(void* self, uint64_t tree, uint64_t node, HaylenString emitter, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Emitters2DClient::kName, "clear", {}}, [&] { static_cast<Emitters2DProvider*>(self)->clear(tree, node, haylen::core::ContractValues::fromC(emitter)); });
    }

    static HaylenResult getFactsEntry(void* self, uint64_t tree, uint64_t node, HaylenString emitter, HaylenParticles2DEmitters2DFacts* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Emitters2DClient::kName, "getFacts", {}}, [&] { *result = Emitters2DClient::Facts::toC(static_cast<Emitters2DProvider*>(self)->getFacts(tree, node, haylen::core::ContractValues::fromC(emitter))); });
    }

    [[nodiscard]] static const HaylenParticles2DEmitters2DTable& getTable() noexcept {
        static constexpr HaylenParticles2DEmitters2DTable table{.setEffect = &Emitters2DProvider::setEffectEntry, .burst = &Emitters2DProvider::burstEntry, .start = &Emitters2DProvider::startEntry, .stop = &Emitters2DProvider::stopEntry, .restart = &Emitters2DProvider::restartEntry, .clear = &Emitters2DProvider::clearEntry, .getFacts = &Emitters2DProvider::getFactsEntry};
        return table;
    }
};

} // namespace haylen::particles2d
