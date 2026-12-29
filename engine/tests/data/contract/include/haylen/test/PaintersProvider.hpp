// The command "haylen engine contract" generates this file from `engine/tests/data/contract/description/test.json`, and the digest of the rest of the file is `8c5629632db31296b08e9b4702061985400343a252e096673f9b01179638f060`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/test/PainterClient.hpp"
#include "haylen/test/PaintersClient.hpp"

namespace haylen::test {

// The base of an implementation of `haylen.test.Painters`, whose object fills the table of the contract with the functions of the class.
class PaintersProvider {
  public:
    virtual ~PaintersProvider() = default;

    PaintersProvider(const PaintersProvider&) = delete;
    PaintersProvider& operator=(const PaintersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PaintersClient getClient() noexcept {
        return PaintersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PaintersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PaintersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] PaintersClient getInner() const noexcept {
        return PaintersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual PaintersClient::Record getRecord() = 0;
    virtual HaylenHandle add(PainterClient painter, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle painter) = 0;
    [[nodiscard]] virtual std::uint32_t paintAll(std::uint32_t strokes, std::string_view label) = 0;

  protected:
    PaintersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult getRecordEntry(void* self, HaylenTestPaintersRecord* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PaintersClient::kName, "getRecord", {}}, [&] { *result = PaintersClient::Record::toC(static_cast<PaintersProvider*>(self)->getRecord()); });
    }

    static HaylenResult addEntry(void* self, HaylenObject painter, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PaintersClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<PainterClient>(painter, PaintersClient::kName, "add", "painter");
            haylen::core::ContractArguments::requireOwner(owner, PaintersClient::kName, "add", "owner");
            *result = static_cast<PaintersProvider*>(self)->add(PainterClient(painter), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle painter, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PaintersClient::kName, "remove", {}}, [&] { static_cast<PaintersProvider*>(self)->remove(painter); });
    }

    static HaylenResult paintAllEntry(void* self, uint32_t strokes, HaylenString label, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PaintersClient::kName, "paintAll", {}}, [&] { *result = static_cast<PaintersProvider*>(self)->paintAll(strokes, haylen::core::ContractValues::fromC(label)); });
    }

    [[nodiscard]] static const HaylenTestPaintersTable& getTable() noexcept {
        static constexpr HaylenTestPaintersTable table{.getRecord = &PaintersProvider::getRecordEntry, .add = &PaintersProvider::addEntry, .remove = &PaintersProvider::removeEntry, .paintAll = &PaintersProvider::paintAllEntry};
        return table;
    }
};

} // namespace haylen::test
