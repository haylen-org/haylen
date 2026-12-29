// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `d431fad98ae113702ff188f612b67c48678932a402f2ee5fe6eb275437f98b0f`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/text/ShaperClient.hpp"
#include "haylen/text/ShapersClient.hpp"

namespace haylen::text {

// The base of an implementation of `haylen.text.Shapers`, whose object fills the table of the contract with the functions of the class.
class ShapersProvider {
  public:
    virtual ~ShapersProvider() = default;

    ShapersProvider(const ShapersProvider&) = delete;
    ShapersProvider& operator=(const ShapersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ShapersClient getClient() noexcept {
        return ShapersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ShapersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ShapersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ShapersClient getInner() const noexcept {
        return ShapersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(ShaperClient shaper, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle shaper) = 0;

  protected:
    ShapersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject shaper, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ShapersClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<ShaperClient>(shaper, ShapersClient::kName, "add", "shaper");
            haylen::core::ContractArguments::requireOwner(owner, ShapersClient::kName, "add", "owner");
            *result = static_cast<ShapersProvider*>(self)->add(ShaperClient(shaper), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle shaper, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ShapersClient::kName, "remove", {}}, [&] { static_cast<ShapersProvider*>(self)->remove(shaper); });
    }

    [[nodiscard]] static const HaylenTextShapersTable& getTable() noexcept {
        static constexpr HaylenTextShapersTable table{.add = &ShapersProvider::addEntry, .remove = &ShapersProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::text
