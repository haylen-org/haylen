// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `eb65c5b6073499c79a09a268bd796b881ba7d18a4dfe44dbd7b85db4d5b455e6`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/text/LanguageSegmenterClient.hpp"
#include "haylen/text/LanguageSegmentersClient.hpp"

namespace haylen::text {

// The base of an implementation of `haylen.text.LanguageSegmenters`, whose object fills the table of the contract with the functions of the class.
class LanguageSegmentersProvider {
  public:
    virtual ~LanguageSegmentersProvider() = default;

    LanguageSegmentersProvider(const LanguageSegmentersProvider&) = delete;
    LanguageSegmentersProvider& operator=(const LanguageSegmentersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LanguageSegmentersClient getClient() noexcept {
        return LanguageSegmentersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LanguageSegmentersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LanguageSegmentersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] LanguageSegmentersClient getInner() const noexcept {
        return LanguageSegmentersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(LanguageSegmenterClient segmenter, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle segmenter) = 0;

  protected:
    LanguageSegmentersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject segmenter, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageSegmentersClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<LanguageSegmenterClient>(segmenter, LanguageSegmentersClient::kName, "add", "segmenter");
            haylen::core::ContractArguments::requireOwner(owner, LanguageSegmentersClient::kName, "add", "owner");
            *result = static_cast<LanguageSegmentersProvider*>(self)->add(LanguageSegmenterClient(segmenter), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle segmenter, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageSegmentersClient::kName, "remove", {}}, [&] { static_cast<LanguageSegmentersProvider*>(self)->remove(segmenter); });
    }

    [[nodiscard]] static const HaylenTextLanguageSegmentersTable& getTable() noexcept {
        static constexpr HaylenTextLanguageSegmentersTable table{.add = &LanguageSegmentersProvider::addEntry, .remove = &LanguageSegmentersProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::text
