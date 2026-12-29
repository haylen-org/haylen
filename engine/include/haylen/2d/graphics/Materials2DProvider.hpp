// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `d7e7025d794ab5873175f6de773a805eb8e4325293e04660cea47e8f0b74e85a`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/graphics/Materials2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics2d {

// The base of an implementation of `haylen.graphics2d.Materials2D`, whose object fills the table of the contract with the functions of the class.
class Materials2DProvider {
  public:
    virtual ~Materials2DProvider() = default;

    Materials2DProvider(const Materials2DProvider&) = delete;
    Materials2DProvider& operator=(const Materials2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Materials2DClient getClient() noexcept {
        return Materials2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Materials2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Materials2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Materials2DClient getInner() const noexcept {
        return Materials2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Materials2DClient::Options& options) = 0;
    virtual void release(HaylenHandle material) = 0;
    virtual void set(HaylenHandle material, std::string_view name, std::span<const float> values) = 0;
    virtual void setTexture(HaylenHandle material, std::string_view name, HaylenHandle texture) = 0;

  protected:
    Materials2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenGraphics2DMaterials2DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Materials2DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS2D_MATERIALS2D_OPTIONS_TYPE, "haylen.graphics2d.Materials2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Materials2DProvider*>(self)->getKnownChains(), Materials2DClient::kName, "create");
            *result = static_cast<Materials2DProvider*>(self)->create(owner, Materials2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle material, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Materials2DClient::kName, "release", {}}, [&] { static_cast<Materials2DProvider*>(self)->release(material); });
    }

    static HaylenResult setEntry(void* self, HaylenHandle material, HaylenString name, const float* values, size_t valuesCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Materials2DClient::kName, "set", {}}, [&] { static_cast<Materials2DProvider*>(self)->set(material, haylen::core::ContractValues::fromC(name), valuesCount == 0 ? std::span<const float>() : std::span<const float>(values, valuesCount)); });
    }

    static HaylenResult setTextureEntry(void* self, HaylenHandle material, HaylenString name, HaylenHandle texture, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Materials2DClient::kName, "setTexture", {}}, [&] { static_cast<Materials2DProvider*>(self)->setTexture(material, haylen::core::ContractValues::fromC(name), texture); });
    }

    [[nodiscard]] static const HaylenGraphics2DMaterials2DTable& getTable() noexcept {
        static constexpr HaylenGraphics2DMaterials2DTable table{.create = &Materials2DProvider::createEntry, .release = &Materials2DProvider::releaseEntry, .set = &Materials2DProvider::setEntry, .setTexture = &Materials2DProvider::setTextureEntry};
        return table;
    }
};

} // namespace haylen::graphics2d
