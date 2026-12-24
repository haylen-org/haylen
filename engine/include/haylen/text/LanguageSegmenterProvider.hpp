// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `3d1d1c6b392407cea2ec9ba3663c536fcf78a68590ea0f5d0e2f83b85eae0e11`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/text/LanguageSegmenterClient.hpp"

namespace haylen::text {

// The base of an implementation of `haylen.text.LanguageSegmenter`, whose object fills the table of the contract with the functions of the class.
class LanguageSegmenterProvider {
  public:
    virtual ~LanguageSegmenterProvider() = default;

    LanguageSegmenterProvider(const LanguageSegmenterProvider&) = delete;
    LanguageSegmenterProvider& operator=(const LanguageSegmenterProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LanguageSegmenterClient getClient() noexcept {
        return LanguageSegmenterClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LanguageSegmenterProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LanguageSegmenterProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool segmentScripts(std::string_view /*text*/, std::span<const HaylenTextLanguageSegmenterScriptRun> /*found*/, HaylenSink /*runs*/) {
        return false;
    }
    [[nodiscard]] virtual bool segmentCharacters(std::string_view /*text*/, std::span<const HaylenTextLanguageSegmenterCharacterStart> /*found*/, HaylenSink /*starts*/) {
        return false;
    }
    [[nodiscard]] virtual bool segmentLines(std::string_view /*text*/, std::string_view /*language*/, std::span<const HaylenTextLanguageSegmenterLineBreak> /*found*/, HaylenSink /*breaks*/) {
        return false;
    }

  protected:
    LanguageSegmenterProvider() = default;

  private:
    static HaylenResult segmentScriptsEntry(void* self, HaylenString text, const HaylenTextLanguageSegmenterScriptRun* found, size_t foundCount, HaylenSink runs, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageSegmenterClient::kName, "segmentScripts", {}}, [&] { *result = static_cast<LanguageSegmenterProvider*>(self)->segmentScripts(haylen::core::ContractValues::fromC(text), foundCount == 0 ? std::span<const HaylenTextLanguageSegmenterScriptRun>() : std::span<const HaylenTextLanguageSegmenterScriptRun>(found, foundCount), runs); });
    }

    static HaylenResult segmentCharactersEntry(void* self, HaylenString text, const HaylenTextLanguageSegmenterCharacterStart* found, size_t foundCount, HaylenSink starts, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageSegmenterClient::kName, "segmentCharacters", {}}, [&] { *result = static_cast<LanguageSegmenterProvider*>(self)->segmentCharacters(haylen::core::ContractValues::fromC(text), foundCount == 0 ? std::span<const HaylenTextLanguageSegmenterCharacterStart>() : std::span<const HaylenTextLanguageSegmenterCharacterStart>(found, foundCount), starts); });
    }

    static HaylenResult segmentLinesEntry(void* self, HaylenString text, HaylenString language, const HaylenTextLanguageSegmenterLineBreak* found, size_t foundCount, HaylenSink breaks, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageSegmenterClient::kName, "segmentLines", {}}, [&] { *result = static_cast<LanguageSegmenterProvider*>(self)->segmentLines(haylen::core::ContractValues::fromC(text), haylen::core::ContractValues::fromC(language), foundCount == 0 ? std::span<const HaylenTextLanguageSegmenterLineBreak>() : std::span<const HaylenTextLanguageSegmenterLineBreak>(found, foundCount), breaks); });
    }

    [[nodiscard]] static const HaylenTextLanguageSegmenterTable& getTable() noexcept {
        static constexpr HaylenTextLanguageSegmenterTable table{.segmentScripts = &LanguageSegmenterProvider::segmentScriptsEntry, .segmentCharacters = &LanguageSegmenterProvider::segmentCharactersEntry, .segmentLines = &LanguageSegmenterProvider::segmentLinesEntry};
        return table;
    }
};

} // namespace haylen::text
