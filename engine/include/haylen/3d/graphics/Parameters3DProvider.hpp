// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `fdb72c3b0fc24729f543eceef7b21a122b6041ad8ddc88611f87eb4cbc62cfe6`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/Parameters3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.Parameters3D`, whose object fills the table of the contract with the functions of the class.
class Parameters3DProvider {
  public:
    virtual ~Parameters3DProvider() = default;

    Parameters3DProvider(const Parameters3DProvider&) = delete;
    Parameters3DProvider& operator=(const Parameters3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Parameters3DClient getClient() noexcept {
        return Parameters3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Parameters3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Parameters3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Parameters3DClient getInner() const noexcept {
        return Parameters3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void set(std::string_view collection, std::string_view uniform, std::span<const float> values) = 0;
    [[nodiscard]] virtual bool remove(std::string_view collection) noexcept = 0;

  protected:
    Parameters3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult setEntry(void* self, HaylenString collection, HaylenString uniform, const float* values, size_t valuesCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Parameters3DClient::kName, "set", {}}, [&] { static_cast<Parameters3DProvider*>(self)->set(haylen::core::ContractValues::fromC(collection), haylen::core::ContractValues::fromC(uniform), valuesCount == 0 ? std::span<const float>() : std::span<const float>(values, valuesCount)); });
    }

    static bool removeEntry(void* self, HaylenString collection) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Parameters3DClient::kName, "remove", {}}, [&]() noexcept { return static_cast<Parameters3DProvider*>(self)->remove(haylen::core::ContractValues::fromC(collection)); });
    }

    [[nodiscard]] static const HaylenGraphics3DParameters3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DParameters3DTable table{.set = &Parameters3DProvider::setEntry, .remove = &Parameters3DProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
