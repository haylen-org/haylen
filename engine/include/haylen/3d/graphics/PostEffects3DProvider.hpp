// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `804e5172f67f84edb24ae7fba6c99b9295eac86bcd284f0d645de4dc9cef8b9f`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/PostEffects3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.PostEffects3D`, whose object fills the table of the contract with the functions of the class.
class PostEffects3DProvider {
  public:
    virtual ~PostEffects3DProvider() = default;

    PostEffects3DProvider(const PostEffects3DProvider&) = delete;
    PostEffects3DProvider& operator=(const PostEffects3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PostEffects3DClient getClient() noexcept {
        return PostEffects3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PostEffects3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PostEffects3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] PostEffects3DClient getInner() const noexcept {
        return PostEffects3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, const PostEffects3DClient::Options& options, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle effect) = 0;
    virtual void set(HaylenHandle effect, std::string_view name, std::span<const float> values) = 0;

  protected:
    PostEffects3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, const HaylenGraphics3DPostEffects3DOptions* options, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PostEffects3DClient::kName, "add", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_POST_EFFECTS3D_OPTIONS_TYPE, "haylen.graphics3d.PostEffects3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<PostEffects3DProvider*>(self)->getKnownChains(), PostEffects3DClient::kName, "add");
            haylen::core::ContractArguments::requireOwner(owner, PostEffects3DClient::kName, "add", "owner");
            *result = static_cast<PostEffects3DProvider*>(self)->add(haylen::core::ContractValues::fromC(name), PostEffects3DClient::Options::fromC(*options), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle effect, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PostEffects3DClient::kName, "remove", {}}, [&] { static_cast<PostEffects3DProvider*>(self)->remove(effect); });
    }

    static HaylenResult setEntry(void* self, HaylenHandle effect, HaylenString name, const float* values, size_t valuesCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PostEffects3DClient::kName, "set", {}}, [&] { static_cast<PostEffects3DProvider*>(self)->set(effect, haylen::core::ContractValues::fromC(name), valuesCount == 0 ? std::span<const float>() : std::span<const float>(values, valuesCount)); });
    }

    [[nodiscard]] static const HaylenGraphics3DPostEffects3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DPostEffects3DTable table{.add = &PostEffects3DProvider::addEntry, .remove = &PostEffects3DProvider::removeEntry, .set = &PostEffects3DProvider::setEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
