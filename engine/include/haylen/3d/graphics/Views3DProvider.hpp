// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `369154cc382dce877936dfb8dd225601b5e44777afb4e8e5f9d90d5706ee4aed`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/graphics/Views3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.Views3D`, whose object fills the table of the contract with the functions of the class.
class Views3DProvider {
  public:
    virtual ~Views3DProvider() = default;

    Views3DProvider(const Views3DProvider&) = delete;
    Views3DProvider& operator=(const Views3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Views3DClient getClient() noexcept {
        return Views3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Views3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Views3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Views3DClient getInner() const noexcept {
        return Views3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void render(HaylenHandle world, HaylenHandle camera, const Views3DClient::Options& options) = 0;

  protected:
    Views3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult renderEntry(void* self, HaylenHandle world, HaylenHandle camera, const HaylenGraphics3DViews3DOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Views3DClient::kName, "render", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_VIEWS3D_OPTIONS_TYPE, "haylen.graphics3d.Views3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Views3DProvider*>(self)->getKnownChains(), Views3DClient::kName, "render");
            static_cast<Views3DProvider*>(self)->render(world, camera, Views3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenGraphics3DViews3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DViews3DTable table{.render = &Views3DProvider::renderEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
