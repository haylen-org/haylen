// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `1d095d4a4488a7a6e470afffa18ae1ee24255b5bd8236fe20d555d817253cae0`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/ai/CurveShapeClient.hpp"
#include "haylen/ai/CurveShapesClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::ai {

// The base of an implementation of `haylen.ai.CurveShapes`, whose object fills the table of the contract with the functions of the class.
class CurveShapesProvider {
  public:
    virtual ~CurveShapesProvider() = default;

    CurveShapesProvider(const CurveShapesProvider&) = delete;
    CurveShapesProvider& operator=(const CurveShapesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] CurveShapesClient getClient() noexcept {
        return CurveShapesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static CurveShapesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<CurveShapesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] CurveShapesClient getInner() const noexcept {
        return CurveShapesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, CurveShapeClient entry, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle entry) = 0;
    [[nodiscard]] virtual CurveShapeClient find(std::string_view name) = 0;

  protected:
    CurveShapesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject entry, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CurveShapesClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<CurveShapeClient>(entry, CurveShapesClient::kName, "add", "entry");
            haylen::core::ContractArguments::requireOwner(owner, CurveShapesClient::kName, "add", "owner");
            *result = static_cast<CurveShapesProvider*>(self)->add(haylen::core::ContractValues::fromC(name), CurveShapeClient(entry), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle entry, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CurveShapesClient::kName, "remove", {}}, [&] { static_cast<CurveShapesProvider*>(self)->remove(entry); });
    }

    static HaylenResult findEntry(void* self, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CurveShapesClient::kName, "find", {}}, [&] { *result = static_cast<CurveShapesProvider*>(self)->find(haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    [[nodiscard]] static const HaylenAiCurveShapesTable& getTable() noexcept {
        static constexpr HaylenAiCurveShapesTable table{.add = &CurveShapesProvider::addEntry, .remove = &CurveShapesProvider::removeEntry, .find = &CurveShapesProvider::findEntry};
        return table;
    }
};

} // namespace haylen::ai
