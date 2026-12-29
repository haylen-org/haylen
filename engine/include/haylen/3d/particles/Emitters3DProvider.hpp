// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `15da6f9feb9be2242a171f29efd60917bfccd86aeecaf04d148dfe56cad8b20a`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/particles/Emitters3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::particles3d {

// The base of an implementation of `haylen.particles3d.Emitters3D`, whose object fills the table of the contract with the functions of the class.
class Emitters3DProvider {
  public:
    virtual ~Emitters3DProvider() = default;

    Emitters3DProvider(const Emitters3DProvider&) = delete;
    Emitters3DProvider& operator=(const Emitters3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Emitters3DClient getClient() noexcept {
        return Emitters3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Emitters3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Emitters3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Emitters3DClient getInner() const noexcept {
        return Emitters3DClient(inner);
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
    [[nodiscard]] virtual Emitters3DClient::Facts getFacts(std::uint64_t tree, std::uint64_t node, std::string_view emitter) = 0;

  protected:
    Emitters3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult setEffectEntry(void* self, uint64_t tree, uint64_t node, HaylenInstance effect, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Emitters3DClient::kName, "setEffect", {}}, [&] { static_cast<Emitters3DProvider*>(self)->setEffect(tree, node, effect); });
    }

    static HaylenResult burstEntry(void* self, uint64_t tree, uint64_t node, HaylenString emitter, uint32_t count, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Emitters3DClient::kName, "burst", {}}, [&] { static_cast<Emitters3DProvider*>(self)->burst(tree, node, haylen::core::ContractValues::fromC(emitter), count); });
    }

    static HaylenResult startEntry(void* self, uint64_t tree, uint64_t node, HaylenString emitter, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Emitters3DClient::kName, "start", {}}, [&] { static_cast<Emitters3DProvider*>(self)->start(tree, node, haylen::core::ContractValues::fromC(emitter)); });
    }

    static HaylenResult stopEntry(void* self, uint64_t tree, uint64_t node, HaylenString emitter, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Emitters3DClient::kName, "stop", {}}, [&] { static_cast<Emitters3DProvider*>(self)->stop(tree, node, haylen::core::ContractValues::fromC(emitter)); });
    }

    static HaylenResult restartEntry(void* self, uint64_t tree, uint64_t node, HaylenString emitter, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Emitters3DClient::kName, "restart", {}}, [&] { static_cast<Emitters3DProvider*>(self)->restart(tree, node, haylen::core::ContractValues::fromC(emitter)); });
    }

    static HaylenResult clearEntry(void* self, uint64_t tree, uint64_t node, HaylenString emitter, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Emitters3DClient::kName, "clear", {}}, [&] { static_cast<Emitters3DProvider*>(self)->clear(tree, node, haylen::core::ContractValues::fromC(emitter)); });
    }

    static HaylenResult getFactsEntry(void* self, uint64_t tree, uint64_t node, HaylenString emitter, HaylenParticles3DEmitters3DFacts* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Emitters3DClient::kName, "getFacts", {}}, [&] { *result = Emitters3DClient::Facts::toC(static_cast<Emitters3DProvider*>(self)->getFacts(tree, node, haylen::core::ContractValues::fromC(emitter))); });
    }

    [[nodiscard]] static const HaylenParticles3DEmitters3DTable& getTable() noexcept {
        static constexpr HaylenParticles3DEmitters3DTable table{.setEffect = &Emitters3DProvider::setEffectEntry, .burst = &Emitters3DProvider::burstEntry, .start = &Emitters3DProvider::startEntry, .stop = &Emitters3DProvider::stopEntry, .restart = &Emitters3DProvider::restartEntry, .clear = &Emitters3DProvider::clearEntry, .getFacts = &Emitters3DProvider::getFactsEntry};
        return table;
    }
};

} // namespace haylen::particles3d
